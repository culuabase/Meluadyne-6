#pragma once
#include <atomic>
#include <memory>
#include <vector>
#include <JuceHeader.h>
#include "PitchEngine.h"

class ToneBlobARAAudioSource : public juce::ARAAudioSource {
public:
    using juce::ARAAudioSource::ARAAudioSource;
    using NotesPtr = std::shared_ptr<const std::vector<toneblob::NoteBlob>>;
    using AudioPtr = std::shared_ptr<const juce::AudioBuffer<float>>;

    // UI-thread mutable copy (never read directly from audio thread!)
    std::vector<toneblob::NoteBlob> detectedNotes;
    bool isAnalyzed = false;
    bool isAnalyzing = false;
    std::atomic<int64_t> lastPlayheadSample { -1 };
    std::atomic<int64_t> previewPlayheadSample { -1 };
    std::atomic<bool> lastHostPlaying { false };
    std::atomic<bool> editorSoloMode { false };
    std::atomic<double> lastHostBpm { 120.0 };
    std::atomic<int> lastTimeSigNum { 4 };
    std::atomic<int> lastTimeSigDen { 4 };

    // Lock-free audition / phrase preview request state (UI -> audio thread)
    std::atomic<uint32_t> auditionSeq { 0 };
    std::atomic<int> auditionMode { 0 }; // 0=stop, 1=single note, 2=phrase preview
    std::atomic<int64_t> auditionStartSample { 0 };
    std::atomic<int64_t> auditionEndSample { 0 };
    std::atomic<float> auditionShiftSemi { 0.0f };
    std::atomic<float> auditionFormant { 0.0f };
    std::atomic<float> auditionGainDb { 0.0f };
    std::atomic<bool> auditionActiveFlag { false };

    void triggerNoteAudition(int64_t startSample, int64_t endSample,
                             float shiftSemi, float formantShift, float gainDb) noexcept {
        if (endSample <= startSample) return;
        auditionStartSample.store(std::max<int64_t>(0, startSample), std::memory_order_relaxed);
        auditionEndSample.store(endSample, std::memory_order_relaxed);
        auditionShiftSemi.store(shiftSemi, std::memory_order_relaxed);
        auditionFormant.store(formantShift, std::memory_order_relaxed);
        auditionGainDb.store(gainDb, std::memory_order_relaxed);
        auditionMode.store(1, std::memory_order_relaxed);
        auditionActiveFlag.store(true, std::memory_order_relaxed);
        auditionSeq.fetch_add(1, std::memory_order_release);
    }

    void triggerPhrasePreview(int64_t startSample, int64_t endSample) noexcept {
        if (endSample <= startSample) return;
        const int64_t safeStart = std::max<int64_t>(0, startSample);
        auditionStartSample.store(safeStart, std::memory_order_relaxed);
        auditionEndSample.store(endSample, std::memory_order_relaxed);
        auditionShiftSemi.store(0.0f, std::memory_order_relaxed);
        auditionFormant.store(0.0f, std::memory_order_relaxed);
        auditionGainDb.store(0.0f, std::memory_order_relaxed);
        previewPlayheadSample.store(safeStart, std::memory_order_relaxed);
        auditionMode.store(2, std::memory_order_relaxed);
        auditionActiveFlag.store(true, std::memory_order_relaxed);
        auditionSeq.fetch_add(1, std::memory_order_release);
    }

    void stopAudition() noexcept {
        auditionMode.store(0, std::memory_order_relaxed);
        auditionActiveFlag.store(false, std::memory_order_relaxed);
        auditionSeq.fetch_add(1, std::memory_order_release);
    }

    // Thread-safe immutable snapshots shared with audio thread
    void publishNotesSnapshot() {
        auto next = std::make_shared<std::vector<toneblob::NoteBlob>>(detectedNotes);
        const juce::SpinLock::ScopedLockType sl(snapshotLock);
        notesSnapshot = std::move(next);
    }

    NotesPtr tryGetNotesSnapshot() const noexcept {
        const juce::SpinLock::ScopedTryLockType sl(snapshotLock);
        if (sl.isLocked()) return notesSnapshot;
        return nullptr;
    }

    void publishAudioSnapshot(AudioPtr audio, double sampleRate) {
        const juce::SpinLock::ScopedLockType sl(snapshotLock);
        audioSnapshot = std::move(audio);
        cachedAudioSampleRate.store(sampleRate, std::memory_order_relaxed);
    }

    AudioPtr tryGetAudioSnapshot() const noexcept {
        const juce::SpinLock::ScopedTryLockType sl(snapshotLock);
        if (sl.isLocked()) return audioSnapshot;
        return nullptr;
    }

    double getCachedAudioSampleRate() const noexcept {
        return cachedAudioSampleRate.load(std::memory_order_relaxed);
    }

    struct VisibleRange {
        int64_t start = 0;
        int64_t end = 0;
        bool operator==(const VisibleRange& o) const noexcept { return start == o.start && end == o.end; }
    };

    std::vector<VisibleRange> collectVisibleRanges(int64_t maxSamples) const;
    bool getVisibleTimeBounds(double& outStartSec, double& outEndSec) const noexcept;
    bool syncNotesToVisibleRanges();

    void analyzeFromHost();
    void writeStateToStream(juce::ARAOutputStream& stream) const;
    bool readStateFromStream(juce::ARAInputStream& stream);

private:
    mutable juce::SpinLock snapshotLock;
    NotesPtr notesSnapshot;
    AudioPtr audioSnapshot;
    std::atomic<double> cachedAudioSampleRate { 48000.0 };
    std::vector<VisibleRange> lastAnalyzedRanges;
    int emptyRegionRetries = 0;
};

class ToneBlobARAAudioModification : public juce::ARAAudioModification {
public:
    using juce::ARAAudioModification::ARAAudioModification;
    std::vector<toneblob::NoteBlob> editedNotes;
    void ensureSyncedWithSource();
};

class ToneBlobARAPlaybackRenderer : public juce::ARAPlaybackRenderer {
public:
    using juce::ARAPlaybackRenderer::ARAPlaybackRenderer;

    void prepareToPlay(double sampleRate,
                       int maximumSamplesPerBlock,
                       int numChannels,
                       juce::AudioProcessor::ProcessingPrecision precision,
                       AlwaysNonRealtime alwaysNonRealtime) override;

    void releaseResources() override;

    bool processBlock(juce::AudioBuffer<float>& buffer,
                      juce::AudioProcessor::Realtime realtime,
                      const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept override;

    void setGlobalParams(const toneblob::PitchParams& p) noexcept {
        const juce::SpinLock::ScopedTryLockType sl(paramsLock);
        if (sl.isLocked()) currentParams = p;
    }

    toneblob::OfflinePitchEngine pitchEngine;
    toneblob::OfflinePitchEngine auditionEngine;

private:
    double currentSampleRate = 48000.0;
    juce::SpinLock paramsLock;
    toneblob::PitchParams currentParams;
    juce::AudioBuffer<float> tempRegionBuffer;
    juce::AudioBuffer<float> tempAuditionBuffer;
    ToneBlobARAAudioSource::NotesPtr cachedNotes;
    ToneBlobARAAudioSource::AudioPtr cachedAudio;
    ToneBlobARAAudioSource* cachedSourcePtr = nullptr;

    // Audio-thread playback state (prevents buzzing on stop & clicks on seek/stop)
    bool wasRenderingRegions = false;
    int64_t expectedNextBlockStart = -1;
    float lastOutSample[2] = { 0.0f, 0.0f };
    float lastAuditionSample = 0.0f;

    // Audio-thread audition playback cursor
    uint32_t seenAuditionSeq = 0;
    int activeAuditionMode = 0;
    int64_t auditionCursor = 0;
    int64_t auditionEnd = 0;
    float auditionShift = 0.0f;
    float auditionFormant = 0.0f;
    float auditionGainDb = 0.0f;
    int auditionTotalLen = 1;
};

class ToneBlobARADocumentController : public juce::ARADocumentControllerSpecialisation {
public:
    using juce::ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

    juce::ARAPlaybackRenderer* doCreatePlaybackRenderer() noexcept override {
        return new ToneBlobARAPlaybackRenderer(getDocumentController());
    }

    juce::ARAAudioSource* doCreateAudioSource(juce::ARADocument* document,
                                              ARA::ARAAudioSourceHostRef hostRef) noexcept override {
        return new ToneBlobARAAudioSource(document, hostRef);
    }

    juce::ARAAudioModification* doCreateAudioModification(
        juce::ARAAudioSource* audioSource,
        ARA::ARAAudioModificationHostRef hostRef,
        const juce::ARAAudioModification* optionalModificationToClone) noexcept override {
        auto* mod = new ToneBlobARAAudioModification(audioSource, hostRef, optionalModificationToClone);
        if (auto* srcMod = dynamic_cast<const ToneBlobARAAudioModification*>(optionalModificationToClone)) {
            mod->editedNotes = srcMod->editedNotes;
        }
        return mod;
    }

    bool doRestoreObjectsFromStream(juce::ARAInputStream& stream, const juce::ARARestoreObjectsFilter* filter) noexcept override;
    bool doStoreObjectsToStream(juce::ARAOutputStream& stream, const juce::ARAStoreObjectsFilter* filter) noexcept override;
};
