#include "AraDocument.h"

namespace {
constexpr uint32_t kStreamMagic = 0x4D4C4432; // 'MLD2'
constexpr uint32_t kStreamVersion = 1;
} // namespace

std::vector<ToneBlobARAAudioSource::VisibleRange> ToneBlobARAAudioSource::collectVisibleRanges(int64_t maxSamples) const {
    std::vector<VisibleRange> raw;
    const double sr = getSampleRate() > 8000.0 ? getSampleRate() : 48000.0;
    const int64_t limit = std::max<int64_t>(0, maxSamples);
    if (limit <= 0) return raw;

    const int64_t minLen = static_cast<int64_t>(sr * 0.02); // ignore tiny <20ms stubs
    for (auto* mod : getAudioModifications()) {
        if (mod == nullptr) continue;
        for (auto* region : mod->getPlaybackRegions()) {
            if (region == nullptr) continue;
            const auto playRange = region->getSampleRange(sr);
            const int64_t regLen = playRange.getLength();
            if (regLen <= 0) continue;
            const int64_t modStart = region->getStartInAudioModificationSamples();
            const int64_t rStart = std::max<int64_t>(0, modStart);
            const int64_t rEnd = std::min<int64_t>(limit, modStart + regLen);
            if (rEnd - rStart >= minLen) {
                raw.push_back({ rStart, rEnd });
            }
        }
    }
    if (raw.empty()) return raw;

    std::sort(raw.begin(), raw.end(), [](const VisibleRange& a, const VisibleRange& b) {
        return a.start < b.start || (a.start == b.start && a.end < b.end);
    });
    const int64_t mergeGap = static_cast<int64_t>(sr * 0.005); // merge touching 5ms seams only
    std::vector<VisibleRange> merged;
    merged.push_back(raw.front());
    for (size_t i = 1; i < raw.size(); ++i) {
        if (raw[i].start <= merged.back().end + mergeGap) {
            merged.back().end = std::max(merged.back().end, raw[i].end);
        } else {
            merged.push_back(raw[i]);
        }
    }
    return merged;
}

bool ToneBlobARAAudioSource::getVisibleTimeBounds(double& outStartSec, double& outEndSec) const noexcept {
    const double sr = getSampleRate() > 8000.0 ? getSampleRate() : 48000.0;
    const int64_t total = std::max<int64_t>(0, getSampleCount());
    const auto ranges = collectVisibleRanges(total);
    if (!ranges.empty()) {
        outStartSec = static_cast<double>(ranges.front().start) / sr;
        outEndSec = static_cast<double>(ranges.back().end) / sr;
        return outEndSec > outStartSec;
    }
    if (!lastAnalyzedRanges.empty()) {
        outStartSec = static_cast<double>(lastAnalyzedRanges.front().start) / sr;
        outEndSec = static_cast<double>(lastAnalyzedRanges.back().end) / sr;
        return outEndSec > outStartSec;
    }
    outStartSec = 0.0;
    outEndSec = static_cast<double>(total) / sr;
    return outEndSec > 0.0;
}

static std::vector<toneblob::NoteBlob> analyzeAudioSlice(const juce::AudioBuffer<float>& audioBuf,
                                                         int64_t rStart, int64_t rEnd,
                                                         double sr) {
    const int64_t clampedStart = std::clamp<int64_t>(rStart, 0, audioBuf.getNumSamples());
    const int64_t clampedEnd = std::clamp<int64_t>(rEnd, clampedStart, audioBuf.getNumSamples());
    const int sliceLen = static_cast<int>(clampedEnd - clampedStart);
    if (sliceLen < static_cast<int>(sr * 0.02)) return {};

    std::vector<toneblob::NoteBlob> notes;
    if (audioBuf.getNumChannels() >= 2) {
        std::vector<float> mono(static_cast<size_t>(sliceLen));
        const float* L = audioBuf.getReadPointer(0) + clampedStart;
        const float* R = audioBuf.getReadPointer(1) + clampedStart;
        for (int i = 0; i < sliceLen; ++i) mono[static_cast<size_t>(i)] = 0.5f * (L[i] + R[i]);
        notes = toneblob::OfflinePitchEngine::analyzeOfflineClip(mono.data(), sliceLen, sr);
    } else {
        notes = toneblob::OfflinePitchEngine::analyzeOfflineClip(audioBuf.getReadPointer(0) + clampedStart, sliceLen, sr);
    }
    for (auto& b : notes) {
        b.startSample += clampedStart;
        b.endSample += clampedStart;
        b.origStartSample += clampedStart;
        b.origEndSample += clampedStart;
    }
    return notes;
}

static std::vector<float> sliceFloatSeries(const std::vector<float>& src, float t0, float t1) {
    if (src.size() < 2 || (t0 <= 0.001f && t1 >= 0.999f)) return src;
    const float span = std::max(0.01f, t1 - t0);
    const size_t outCount = std::clamp<size_t>(static_cast<size_t>(std::lround(static_cast<double>(src.size()) * span)), 8, src.size());
    std::vector<float> out(outCount);
    const float maxIdx = static_cast<float>(src.size() - 1);
    for (size_t i = 0; i < outCount; ++i) {
        const float u = (outCount > 1) ? static_cast<float>(i) / static_cast<float>(outCount - 1) : 0.0f;
        const float tn = std::clamp(t0 + span * u, 0.0f, 1.0f);
        const float pos = tn * maxIdx;
        const size_t i0 = std::min<size_t>(static_cast<size_t>(pos), src.size() - 1);
        const size_t i1 = std::min<size_t>(i0 + 1, src.size() - 1);
        const float frac = pos - static_cast<float>(i0);
        out[i] = src[i0] + (src[i1] - src[i0]) * frac;
    }
    return out;
}

static std::vector<toneblob::CurveNode> remapCurveToSubrange(const std::vector<toneblob::CurveNode>& curve, float t0, float t1) {
    if (curve.size() < 2 || (t0 <= 0.001f && t1 >= 0.999f)) return curve;
    const float span = std::max(0.01f, t1 - t0);
    std::vector<toneblob::CurveNode> out;

    bool hit0 = false, hit1 = false;
    const float off0 = toneblob::OfflinePitchEngine::evaluateCustomCurve(curve, t0, hit0);
    const float off1 = toneblob::OfflinePitchEngine::evaluateCustomCurve(curve, t1, hit1);
    if (!hit0 || !hit1) return {};

    bool hasZero = false;
    bool hasOne = false;
    for (const auto& nd : curve) {
        if (nd.t < t0 - 1e-4f || nd.t > t1 + 1e-4f) continue;
        const float nt = std::clamp((nd.t - t0) / span, 0.0f, 1.0f);
        if (nt <= 0.005f) hasZero = true;
        if (nt >= 0.995f) hasOne = true;
        out.push_back({ nt, std::clamp(nd.offset, -6.0f, 6.0f) });
    }
    if (!hasZero) out.insert(out.begin(), { 0.0f, std::clamp(off0, -6.0f, 6.0f) });
    if (!hasOne) out.push_back({ 1.0f, std::clamp(off1, -6.0f, 6.0f) });
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
    return out.size() >= 2 ? out : std::vector<toneblob::CurveNode>{};
}

void ToneBlobARAAudioSource::analyzeFromHost() {
    if (isAnalyzed || isAnalyzing) return;
    const auto numSamples = getSampleCount();
    const auto sr = getSampleRate();
    if (numSamples <= 0 || sr <= 0.0) return;

    const auto maxCacheSamples = static_cast<int64_t>(sr * 300.0);
    const int cacheSamples = static_cast<int>(std::min<int64_t>(numSamples, maxCacheSamples));

    // Only analyze visible playback regions across the FULL source length (never confuse past-5-min clips with empty!)
    auto ranges = collectVisibleRanges(numSamples);
    if (ranges.empty()) {
        // Give Cubase ~2 seconds (at ~24Hz timer) to attach ARAPlaybackRegion objects before falling back
        if (emptyRegionRetries < 48) {
            ++emptyRegionRetries;
            return;
        }
        const int64_t fallbackEnd = std::min<int64_t>(cacheSamples, static_cast<int64_t>(sr * 120.0));
        ranges.push_back({ 0, fallbackEnd });
    }

    isAnalyzing = true;
    juce::ARAAudioSourceReader reader(this);

    // Cache up to 5 minutes of audio in RAM so real-time Cubase playback never calls host reader on the audio thread!
    const bool readStereo = (reader.numChannels >= 2);
    auto audioBuf = std::make_shared<juce::AudioBuffer<float>>(readStereo ? 2 : 1, cacheSamples);
    audioBuf->clear();

    if (reader.read(audioBuf.get(), 0, cacheSamples, 0, true, readStereo)) {
        publishAudioSnapshot(audioBuf, sr);

        std::vector<toneblob::NoteBlob> combined;
        int64_t totalAnalyzed = 0;
        const int64_t maxAnalyzeTotal = static_cast<int64_t>(sr * 120.0);
        for (const auto& rg : ranges) {
            if (totalAnalyzed >= maxAnalyzeTotal) break;
            const int64_t allowedEnd = std::min<int64_t>(rg.end, rg.start + (maxAnalyzeTotal - totalAnalyzed));
            if (rg.start < cacheSamples) {
                const int64_t cachedEnd = std::min<int64_t>(allowedEnd, cacheSamples);
                auto sliceNotes = analyzeAudioSlice(*audioBuf, rg.start, cachedEnd, sr);
                totalAnalyzed += std::max<int64_t>(0, cachedEnd - rg.start);
                combined.insert(combined.end(), sliceNotes.begin(), sliceNotes.end());
            }
            if (allowedEnd > cacheSamples && totalAnalyzed < maxAnalyzeTotal) {
                const int64_t extStart = std::max<int64_t>(rg.start, cacheSamples);
                const int64_t extEnd = std::min<int64_t>(allowedEnd, extStart + (maxAnalyzeTotal - totalAnalyzed));
                const int extLen = static_cast<int>(extEnd - extStart);
                if (extLen >= static_cast<int>(sr * 0.02)) {
                    juce::AudioBuffer<float> extBuf(readStereo ? 2 : 1, extLen);
                    extBuf.clear();
                    if (reader.read(&extBuf, 0, extLen, extStart, true, readStereo)) {
                        auto extNotes = analyzeAudioSlice(extBuf, 0, extLen, sr);
                        for (auto& nb : extNotes) {
                            nb.startSample += extStart;
                            nb.endSample += extStart;
                            nb.origStartSample += extStart;
                            nb.origEndSample += extStart;
                        }
                        totalAnalyzed += extLen;
                        combined.insert(combined.end(), extNotes.begin(), extNotes.end());
                    }
                }
            }
        }
        std::sort(combined.begin(), combined.end(), [](const auto& a, const auto& b) {
            return a.startSample < b.startSample;
        });

        detectedNotes = std::move(combined);
        lastAnalyzedRanges = std::move(ranges);
        isAnalyzed = true;
        publishNotesSnapshot();
    }
    isAnalyzing = false;
}

bool ToneBlobARAAudioSource::syncNotesToVisibleRanges() {
    if (!isAnalyzed || isAnalyzing) return false;
    const auto audioSnap = tryGetAudioSnapshot();
    const double sr = getSampleRate() > 8000.0 ? getSampleRate() : 48000.0;
    const int64_t totalSrc = std::max<int64_t>(0, getSampleCount());
    const int64_t cacheLimit = audioSnap != nullptr ? static_cast<int64_t>(audioSnap->getNumSamples()) : totalSrc;
    if (totalSrc <= 0) return false;

    const auto nextRanges = collectVisibleRanges(totalSrc);
    if (nextRanges.empty() || nextRanges == lastAnalyzedRanges) return false;

    const int64_t minKeepLen = static_cast<int64_t>(sr * 0.02);

    // 1. Keep & clamp existing notes strictly inside the new visible regions (preserves user edits & slices curves proportionally!)
    std::vector<toneblob::NoteBlob> kept;
    kept.reserve(detectedNotes.size());
    for (auto b : detectedNotes) {
        const int64_t origStart = b.startSample;
        const int64_t origEnd = b.endSample;
        int64_t bestOverlap = 0;
        int64_t bestStart = origStart;
        int64_t bestEnd = origEnd;
        for (const auto& rg : nextRanges) {
            const int64_t ovStart = std::max(origStart, rg.start);
            const int64_t ovEnd = std::min(origEnd, rg.end);
            const int64_t ov = ovEnd - ovStart;
            if (ov > bestOverlap) {
                bestOverlap = ov;
                bestStart = ovStart;
                bestEnd = ovEnd;
            }
        }
        if (bestOverlap >= minKeepLen) {
            if (bestStart > origStart || bestEnd < origEnd) {
                const double origLen = std::max<double>(1.0, static_cast<double>(origEnd - origStart));
                const float t0 = std::clamp(static_cast<float>((bestStart - origStart) / origLen), 0.0f, 0.99f);
                const float t1 = std::clamp(static_cast<float>((bestEnd - origStart) / origLen), t0 + 0.01f, 1.0f);
                b.contour = sliceFloatSeries(b.contour, t0, t1);
                b.envPeaks = sliceFloatSeries(b.envPeaks, t0, t1);
                if (b.customCurve.size() >= 2) {
                    b.customCurve = remapCurveToSubrange(b.customCurve, t0, t1);
                }
            }
            b.startSample = bestStart;
            b.endSample = bestEnd;
            b.origStartSample = std::clamp(b.origStartSample, bestStart, bestEnd);
            b.origEndSample = std::clamp(b.origEndSample, b.origStartSample, bestEnd);
            kept.push_back(std::move(b));
        }
    }

    // 2. If user dragged a clip edge outward to reveal previously trimmed audio, analyze ONLY the newly exposed spans
    if (audioSnap != nullptr && !lastAnalyzedRanges.empty()) {
        std::vector<VisibleRange> newSpans;
        for (const auto& rg : nextRanges) {
            int64_t cursor = rg.start;
            for (const auto& oldRg : lastAnalyzedRanges) {
                if (oldRg.end <= cursor) continue;
                if (oldRg.start >= rg.end) break;
                if (oldRg.start > cursor) {
                    newSpans.push_back({ cursor, std::min(rg.end, oldRg.start) });
                }
                cursor = std::max(cursor, oldRg.end);
                if (cursor >= rg.end) break;
            }
            if (cursor < rg.end) {
                newSpans.push_back({ cursor, rg.end });
            }
        }
        for (const auto& sp : newSpans) {
            const int64_t spEnd = std::min<int64_t>(sp.end, cacheLimit);
            if (spEnd - sp.start < minKeepLen) continue;
            auto extra = analyzeAudioSlice(*audioSnap, sp.start, spEnd, sr);
            kept.insert(kept.end(), extra.begin(), extra.end());
        }
    }

    std::sort(kept.begin(), kept.end(), [](const auto& a, const auto& b) {
        return a.startSample < b.startSample;
    });
    detectedNotes = std::move(kept);
    lastAnalyzedRanges = nextRanges;
    publishNotesSnapshot();
    return true;
}

void ToneBlobARAAudioSource::writeStateToStream(juce::ARAOutputStream& stream) const {
    juce::MemoryBlock mb;
    {
        juce::MemoryOutputStream out(mb, false);
        out.writeInt(static_cast<int>(kStreamMagic));
        out.writeInt(static_cast<int>(kStreamVersion));
        out.writeInt(static_cast<int>(detectedNotes.size()));
        for (const auto& b : detectedNotes) {
            out.writeInt64(b.startSample);
            out.writeInt64(b.endSample);
            out.writeInt64(b.origStartSample);
            out.writeInt64(b.origEndSample);
            out.writeFloat(b.origMidi);
            out.writeFloat(b.targetMidi);
            out.writeFloat(b.driftPct);
            out.writeFloat(b.modulationPct);
            out.writeFloat(b.formantShift);
            out.writeFloat(b.gainDb);
            out.writeFloat(b.transitionSmoothPct);
            out.writeFloat(b.attackPct);
            out.writeFloat(b.transitionMs);
            out.writeBool(b.isSibilant);
            out.writeBool(b.vibEnabled);
            out.writeFloat(b.vibDepthCents);
            out.writeFloat(b.vibOnsetPct);
            out.writeFloat(b.vibRateHz);
            out.writeFloat(b.vibNaturalPct);
            out.writeFloat(b.vibFadeInPct);
            out.writeFloat(b.vibTailDropCents);

            out.writeInt(static_cast<int>(b.customCurve.size()));
            for (const auto& nd : b.customCurve) {
                out.writeFloat(nd.t);
                out.writeFloat(nd.offset);
            }
            out.writeInt(static_cast<int>(b.contour.size()));
            for (float c : b.contour) out.writeFloat(c);
            out.writeInt(static_cast<int>(b.envPeaks.size()));
            for (float e : b.envPeaks) out.writeFloat(e);
        }
    }
    stream.writeInt64(static_cast<int64_t>(mb.getSize()));
    if (mb.getSize() > 0) stream.write(mb.getData(), mb.getSize());
}

bool ToneBlobARAAudioSource::readStateFromStream(juce::ARAInputStream& stream) {
    if (stream.isExhausted()) return false;
    const int64_t byteSize = stream.readInt64();
    if (byteSize <= 0 || byteSize > 64 * 1024 * 1024) return false;
    juce::MemoryBlock mb(static_cast<size_t>(byteSize));
    if (stream.read(mb.getData(), static_cast<int>(byteSize)) != static_cast<int>(byteSize)) return false;

    juce::MemoryInputStream in(mb, false);
    const uint32_t magic = static_cast<uint32_t>(in.readInt());
    const uint32_t ver = static_cast<uint32_t>(in.readInt());
    if (magic != kStreamMagic || ver != kStreamVersion) return false;

    const int count = in.readInt();
    if (count < 0 || count > 20000) return false;
    std::vector<toneblob::NoteBlob> loaded;
    loaded.reserve(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i) {
        toneblob::NoteBlob b;
        b.startSample = in.readInt64();
        b.endSample = in.readInt64();
        b.origStartSample = in.readInt64();
        b.origEndSample = in.readInt64();
        b.origMidi = in.readFloat();
        b.targetMidi = in.readFloat();
        b.driftPct = in.readFloat();
        b.modulationPct = in.readFloat();
        b.formantShift = in.readFloat();
        b.gainDb = in.readFloat();
        b.transitionSmoothPct = in.readFloat();
        b.attackPct = in.readFloat();
        b.transitionMs = in.readFloat();
        b.isSibilant = in.readBool();
        b.vibEnabled = in.readBool();
        b.vibDepthCents = in.readFloat();
        b.vibOnsetPct = in.readFloat();
        b.vibRateHz = in.readFloat();
        b.vibNaturalPct = in.readFloat();
        b.vibFadeInPct = in.readFloat();
        b.vibTailDropCents = in.readFloat();

        const int cc = std::clamp(in.readInt(), 0, 2000);
        b.customCurve.resize(static_cast<size_t>(cc));
        for (int k = 0; k < cc; ++k) {
            b.customCurve[static_cast<size_t>(k)].t = in.readFloat();
            b.customCurve[static_cast<size_t>(k)].offset = in.readFloat();
        }
        const int cn = std::clamp(in.readInt(), 0, 512);
        b.contour.resize(static_cast<size_t>(cn));
        for (int k = 0; k < cn; ++k) b.contour[static_cast<size_t>(k)] = in.readFloat();
        const int en = std::clamp(in.readInt(), 0, 512);
        b.envPeaks.resize(static_cast<size_t>(en));
        for (int k = 0; k < en; ++k) b.envPeaks[static_cast<size_t>(k)] = in.readFloat();
        if (!b.isSibilant) {
            loaded.push_back(std::move(b));
        }
    }
    detectedNotes = std::move(loaded);
    toneblob::OfflinePitchEngine::stitchConnectedNotes(detectedNotes, getSampleRate(), false);
    lastAnalyzedRanges = collectVisibleRanges(getSampleCount());
    isAnalyzed = true;
    publishNotesSnapshot();
    return true;
}

void ToneBlobARAAudioModification::ensureSyncedWithSource() {
    if (!editedNotes.empty()) return;
    if (auto* src = dynamic_cast<ToneBlobARAAudioSource*>(getAudioSource())) {
        if (!src->isAnalyzed) src->analyzeFromHost();
        editedNotes = src->detectedNotes;
    }
}

void ToneBlobARAPlaybackRenderer::prepareToPlay(double sampleRate,
                                                int maximumSamplesPerBlock,
                                                int numChannels,
                                                juce::AudioProcessor::ProcessingPrecision /*precision*/,
                                                AlwaysNonRealtime /*alwaysNonRealtime*/) {
    currentSampleRate = sampleRate > 8000.0 ? sampleRate : 48000.0;
    pitchEngine.prepare(currentSampleRate, maximumSamplesPerBlock);
    auditionEngine.prepare(currentSampleRate, maximumSamplesPerBlock);
    const int allocCh = std::max(2, numChannels);
    const int allocSamples = std::max(2048, maximumSamplesPerBlock * 4);
    tempRegionBuffer.setSize(allocCh, allocSamples);
    tempAuditionBuffer.setSize(1, allocSamples);
    wasRenderingRegions = false;
    expectedNextBlockStart = -1;
    lastOutSample[0] = lastOutSample[1] = 0.0f;
    lastAuditionSample = 0.0f;
    seenAuditionSeq = 0;
    activeAuditionMode = 0;
}

void ToneBlobARAPlaybackRenderer::releaseResources() {
    pitchEngine.reset();
    auditionEngine.reset();
    tempRegionBuffer.setSize(0, 0);
    tempAuditionBuffer.setSize(0, 0);
    cachedNotes.reset();
    cachedAudio.reset();
    cachedSourcePtr = nullptr;
    wasRenderingRegions = false;
    expectedNextBlockStart = -1;
    lastOutSample[0] = lastOutSample[1] = 0.0f;
    lastAuditionSample = 0.0f;
    activeAuditionMode = 0;
}

bool ToneBlobARAPlaybackRenderer::processBlock(juce::AudioBuffer<float>& buffer,
                                               juce::AudioProcessor::Realtime realtime,
                                               const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept {
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0) return true;
    buffer.clear();

    // Resolve host timeline position safely (samples preferred, seconds fallback)
    int64_t blockStart = -1;
    if (const auto timeInSamples = positionInfo.getTimeInSamples(); timeInSamples.hasValue()) {
        blockStart = *timeInSamples;
    } else if (const auto timeInSec = positionInfo.getTimeInSeconds(); timeInSec.hasValue()) {
        blockStart = static_cast<int64_t>(std::llround(*timeInSec * currentSampleRate));
    }
    const bool isHostPlaying = positionInfo.getIsPlaying();
    const bool isOffline = (realtime == juce::AudioProcessor::Realtime::no);
    const bool shouldRenderRegion = (blockStart >= 0) && (isHostPlaying || isOffline);
    const auto bpmOpt = positionInfo.getBpm();
    const auto tsOpt = positionInfo.getTimeSignature();

    toneblob::PitchParams localParams;
    {
        const juce::SpinLock::ScopedTryLockType sl(paramsLock);
        if (sl.isLocked()) localParams = currentParams;
    }

    ToneBlobARAAudioSource* activeSource = nullptr;

    // 1. Update host metadata & playhead, and ONLY render vocal regions when playing or exporting offline!
    // (Rendering while stopped repeats the same 512-sample slice forever and causes a loud ~94 Hz buzz!)
    if (blockStart >= 0) {
        const int64_t blockEnd = blockStart + numSamples;

        const int64_t seekThreshold = std::max<int64_t>(2048, static_cast<int64_t>(numSamples) * 4);
        if (shouldRenderRegion && expectedNextBlockStart >= 0 && std::abs(blockStart - expectedNextBlockStart) > seekThreshold) {
            // Transport genuinely jumped/seeked — flush stale pitch-engine grain buffers cleanly
            pitchEngine.reset();
        }

        if (!shouldRenderRegion && wasRenderingRegions) {
            // Smooth 2.6ms decay tail on the exact block when user hits Stop so there is zero click or buzz
            const int fadeLen = std::min(numSamples, 128);
            const int outCh = std::min(2, buffer.getNumChannels());
            for (int ch = 0; ch < outCh; ++ch) {
                float* dst = buffer.getWritePointer(ch);
                const float startVal = lastOutSample[ch];
                for (int i = 0; i < fadeLen; ++i) {
                    const float g = 1.0f - static_cast<float>(i + 1) / static_cast<float>(fadeLen);
                    dst[i] = startVal * g * g;
                }
            }
            pitchEngine.reset();
            lastOutSample[0] = lastOutSample[1] = 0.0f;
            wasRenderingRegions = false;
            expectedNextBlockStart = -1;
        }

        for (auto* region : getPlaybackRegions()) {
            if (region == nullptr) continue;
            auto* mod = region->getAudioModification();
            if (mod == nullptr) continue;
            auto* source = mod->getAudioSource();
            if (source == nullptr) continue;

            auto* tbSrc = dynamic_cast<ToneBlobARAAudioSource*>(source);
            if (tbSrc != nullptr) {
                activeSource = tbSrc;
                cachedSourcePtr = tbSrc;
                tbSrc->lastHostPlaying.store(isHostPlaying, std::memory_order_relaxed);
                if (bpmOpt.hasValue() && *bpmOpt > 20.0) {
                    tbSrc->lastHostBpm.store(*bpmOpt, std::memory_order_relaxed);
                }
                if (tsOpt.hasValue()) {
                    tbSrc->lastTimeSigNum.store(tsOpt->numerator, std::memory_order_relaxed);
                    tbSrc->lastTimeSigDen.store(tsOpt->denominator, std::memory_order_relaxed);
                }
                if (auto freshNotes = tbSrc->tryGetNotesSnapshot()) {
                    cachedNotes = std::move(freshNotes);
                }
                if (auto freshAudio = tbSrc->tryGetAudioSnapshot()) {
                    cachedAudio = std::move(freshAudio);
                }
            }

            const auto regionRange = region->getSampleRange(currentSampleRate);
            const int64_t regStart = regionRange.getStart();
            const int64_t regEnd = regionRange.getEnd();

            // Always sync orange playhead with Cubase cursor (both playing and stopped!)
            const double srcSr = source->getSampleRate() > 8000.0 ? source->getSampleRate() : currentSampleRate;
            const double srRatio = srcSr / currentSampleRate;
            if (tbSrc != nullptr && blockEnd > regStart && blockStart < regEnd) {
                const int64_t relHost = std::max<int64_t>(0, blockStart - regStart);
                const int64_t phSrc = region->getStartInAudioModificationSamples() + static_cast<int64_t>(std::llround(relHost * srRatio));
                tbSrc->lastPlayheadSample.store(phSrc, std::memory_order_relaxed);
            }

            if (!shouldRenderRegion) continue;
            if (regEnd <= blockStart || regStart >= blockEnd) continue;

            const int64_t overlapStart = std::max(blockStart, regStart);
            const int64_t overlapEnd = std::min(blockEnd, regEnd);
            const int count = static_cast<int>(overlapEnd - overlapStart);
            if (count <= 0 || count > tempRegionBuffer.getNumSamples()) continue;

            const int dstOffset = static_cast<int>(overlapStart - blockStart);
            const int64_t srcSamplePos = region->getStartInAudioModificationSamples()
                + static_cast<int64_t>(std::llround((overlapStart - regStart) * srRatio));
            const int64_t totalSrcLen = source->getSampleCount();
            if (srcSamplePos >= totalSrcLen || srcSamplePos + count <= 0) continue;

            tempRegionBuffer.clear(0, count);
            bool gotAudio = false;

            // Fast lock-free path: read directly from RAM-cached AudioBuffer (with cubic resampling when srcSr != hostSr!)
            const bool needResample = std::abs(srRatio - 1.0) > 1.0e-4;
            if (cachedAudio != nullptr && tbSrc != nullptr && srcSamplePos >= 0
                && srcSamplePos < cachedAudio->getNumSamples()) {
                const int cachedCh = cachedAudio->getNumChannels();
                const int64_t cacheLen = cachedAudio->getNumSamples();
                const float* L0 = cachedAudio->getReadPointer(0);
                const float* R0 = cachedCh >= 2 ? cachedAudio->getReadPointer(1) : nullptr;
                float* dst = tempRegionBuffer.getWritePointer(0);
                if (!needResample) {
                    const int64_t avail = std::max<int64_t>(0, cacheLen - srcSamplePos);
                    const int toCopy = static_cast<int>(std::min<int64_t>(count, avail));
                    if (toCopy > 0) {
                        const float* L = L0 + srcSamplePos;
                        if (R0 != nullptr) {
                            const float* R = R0 + srcSamplePos;
                            for (int i = 0; i < toCopy; ++i) dst[i] = 0.5f * (L[i] + R[i]);
                        } else {
                            std::copy(L, L + toCopy, dst);
                        }
                        gotAudio = true;
                    }
                } else {
                    auto readMono = [&](int64_t idx) noexcept -> float {
                        const int64_t ci = std::clamp<int64_t>(idx, 0, cacheLen - 1);
                        return R0 != nullptr ? 0.5f * (L0[ci] + R0[ci]) : L0[ci];
                    };
                    for (int i = 0; i < count; ++i) {
                        const double fPos = static_cast<double>(srcSamplePos) + static_cast<double>(i) * srRatio;
                        if (fPos >= static_cast<double>(cacheLen)) break;
                        const int64_t i1 = static_cast<int64_t>(fPos);
                        const float t = static_cast<float>(fPos - static_cast<double>(i1));
                        const float v0 = readMono(i1 - 1);
                        const float v1 = readMono(i1);
                        const float v2 = readMono(i1 + 1);
                        const float v3 = readMono(i1 + 2);
                        const float c0 = v1;
                        const float c1 = 0.5f * (v2 - v0);
                        const float c2 = v0 - 2.5f * v1 + 2.0f * v2 - 0.5f * v3;
                        const float c3 = 0.5f * (v3 - v0) + 1.5f * (v1 - v2);
                        dst[i] = ((c3 * t + c2) * t + c1) * t + c0;
                        gotAudio = true;
                    }
                }
            }

            // Fallback path if clip is longer than cache or not yet analyzed
            if (!gotAudio && source->isSampleAccessEnabled()) {
                const int64_t readStart = std::max<int64_t>(0, srcSamplePos);
                const int dstSkip = static_cast<int>(readStart - srcSamplePos);
                const int readCount = static_cast<int>(std::min<int64_t>(count - dstSkip, totalSrcLen - readStart));
                if (readCount > 0) {
                    juce::ARAAudioSourceReader reader(source);
                    const bool stereoReader = (reader.numChannels >= 2);
                    if (reader.read(&tempRegionBuffer, dstSkip, readCount, readStart, true, stereoReader)) {
                        if (stereoReader && tempRegionBuffer.getNumChannels() >= 2) {
                            float* dst0 = tempRegionBuffer.getWritePointer(0) + dstSkip;
                            const float* dst1 = tempRegionBuffer.getReadPointer(1) + dstSkip;
                            for (int i = 0; i < readCount; ++i) dst0[i] = 0.5f * (dst0[i] + dst1[i]);
                        }
                        gotAudio = true;
                    }
                }
            }

            if (!gotAudio) continue;

            // Process in ultra-smooth 64-sample (~1.3ms) sub-blocks for artifact-free vocal transitions
            constexpr int kSubBlock = 64;
            float* regPtr = tempRegionBuffer.getWritePointer(0);
            for (int off = 0; off < count; off += kSubBlock) {
                const int subLen = std::min(kSubBlock, count - off);
                float noteShift = 0.0f;
                float noteFormant = 0.0f;
                float noteGain = 0.0f;
                if (tbSrc != nullptr && cachedNotes != nullptr && !localParams.bypassed) {
                    const int64_t subMid = srcSamplePos + static_cast<int64_t>(std::llround((off + subLen * 0.5) * srRatio));
                    toneblob::OfflinePitchEngine::evaluateClipCorrectionAt(*cachedNotes, subMid, srcSr,
                                                                           noteShift, noteFormant, noteGain);
                }
                pitchEngine.process(regPtr + off, subLen, localParams,
                                    true, noteShift, noteFormant, noteGain);
            }

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                buffer.addFrom(ch, dstOffset, tempRegionBuffer, 0, 0, count);
            }
        }

        if (shouldRenderRegion) {
            wasRenderingRegions = true;
            expectedNextBlockStart = blockEnd;
            const int chCount = std::min(2, buffer.getNumChannels());
            for (int ch = 0; ch < chCount; ++ch) {
                lastOutSample[ch] = buffer.getSample(ch, numSamples - 1);
            }
            if (chCount == 1) lastOutSample[1] = lastOutSample[0];
        }
    } else if (wasRenderingRegions) {
        pitchEngine.reset();
        lastOutSample[0] = lastOutSample[1] = 0.0f;
        wasRenderingRegions = false;
        expectedNextBlockStart = -1;
    }

    // 2. Real-time in-editor Note Audition & Phrase Preview playback (works even when Cubase transport is stopped!)
    if (activeSource == nullptr) activeSource = cachedSourcePtr;
    if (activeSource != nullptr) {
        if (auto freshNotes = activeSource->tryGetNotesSnapshot()) cachedNotes = std::move(freshNotes);
        if (auto freshAudio = activeSource->tryGetAudioSnapshot()) cachedAudio = std::move(freshAudio);

        const uint32_t seq = activeSource->auditionSeq.load(std::memory_order_acquire);
        if (seq != seenAuditionSeq) {
            seenAuditionSeq = seq;
            const int nextMode = activeSource->auditionMode.load(std::memory_order_relaxed);
            const bool startingFresh = (activeAuditionMode == 0 && nextMode != 0);
            const int64_t nextStart = activeSource->auditionStartSample.load(std::memory_order_relaxed);
            const bool jumpedOrNewNote = startingFresh || activeAuditionMode == 0 || nextMode == 1
                || std::abs(nextStart - auditionCursor) > 512;
            activeAuditionMode = nextMode;
            auditionCursor = nextStart;
            auditionEnd = activeSource->auditionEndSample.load(std::memory_order_relaxed);
            auditionShift = activeSource->auditionShiftSemi.load(std::memory_order_relaxed);
            auditionFormant = activeSource->auditionFormant.load(std::memory_order_relaxed);
            auditionGainDb = activeSource->auditionGainDb.load(std::memory_order_relaxed);
            auditionTotalLen = static_cast<int>(std::max<int64_t>(1, auditionEnd - auditionCursor));
            if (jumpedOrNewNote) {
                auditionEngine.reset();
                if (activeAuditionMode == 0 && std::abs(lastAuditionSample) > 1e-5f) {
                    const int fadeLen = std::min(numSamples, 128);
                    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                        float* dst = buffer.getWritePointer(ch);
                        for (int i = 0; i < fadeLen; ++i) {
                            const float g = 1.0f - static_cast<float>(i + 1) / static_cast<float>(fadeLen);
                            dst[i] += lastAuditionSample * g * g;
                        }
                    }
                    lastAuditionSample = 0.0f;
                }
            }
        }

        // Smart Vovious-style transport: if host starts playing while Solo is OFF, yield immediately so two voices never overlap.
        if (isHostPlaying && activeAuditionMode == 2 && !activeSource->editorSoloMode.load(std::memory_order_relaxed)) {
            activeAuditionMode = 0;
            activeSource->auditionMode.store(0, std::memory_order_relaxed);
            activeSource->auditionActiveFlag.store(false, std::memory_order_relaxed);
            auditionEngine.reset();
            lastAuditionSample = 0.0f;
        }
        if (activeAuditionMode != 0 && numSamples <= tempAuditionBuffer.getNumSamples()) {
            const int64_t cacheLen = (cachedAudio != nullptr) ? cachedAudio->getNumSamples() : 0;
            if (auditionCursor >= auditionEnd) {
                activeSource->previewPlayheadSample.store(auditionEnd, std::memory_order_relaxed);
                activeAuditionMode = 0;
                activeSource->auditionActiveFlag.store(false, std::memory_order_relaxed);
                auditionEngine.reset();
                lastAuditionSample = 0.0f;
            } else if (activeAuditionMode == 2 && (cachedAudio == nullptr || auditionCursor >= cacheLen)) {
                // Playbar travels silently past clip end (or before audio cache loads) just like Melodyne
                activeSource->previewPlayheadSample.store(auditionCursor, std::memory_order_relaxed);
                auditionEngine.reset();
                lastAuditionSample = 0.0f;
                const int64_t step = std::min<int64_t>(numSamples, auditionEnd - auditionCursor);
                auditionCursor += std::max<int64_t>(1, step);
            } else if (cachedAudio == nullptr || auditionCursor >= cacheLen) {
                activeAuditionMode = 0;
                activeSource->auditionActiveFlag.store(false, std::memory_order_relaxed);
                auditionEngine.reset();
                lastAuditionSample = 0.0f;
            } else {
                const double audSrcSr = activeSource->getCachedAudioSampleRate() > 8000.0
                    ? activeSource->getCachedAudioSampleRate() : currentSampleRate;
                const double audRatio = audSrcSr / currentSampleRate;
                const bool audResample = std::abs(audRatio - 1.0) > 1.0e-4;
                const int64_t maxOutFromSrc = static_cast<int64_t>(
                    std::ceil(static_cast<double>(std::max<int64_t>(0, std::min(auditionEnd, cacheLen) - auditionCursor)) / audRatio)
                );
                const int avail = static_cast<int>(std::min<int64_t>(numSamples, std::max<int64_t>(0, maxOutFromSrc)));
                if (avail > 0) {
                    const float* L0 = cachedAudio->getReadPointer(0);
                    const float* R0 = cachedAudio->getNumChannels() >= 2 ? cachedAudio->getReadPointer(1) : nullptr;
                    float* dst = tempAuditionBuffer.getWritePointer(0);
                    if (!audResample) {
                        const float* L = L0 + auditionCursor;
                        if (R0 != nullptr) {
                            const float* R = R0 + auditionCursor;
                            for (int i = 0; i < avail; ++i) dst[i] = 0.5f * (L[i] + R[i]);
                        } else {
                            std::copy(L, L + avail, dst);
                        }
                    } else {
                        auto readAudMono = [&](int64_t idx) noexcept -> float {
                            const int64_t ci = std::clamp<int64_t>(idx, 0, cacheLen - 1);
                            return R0 != nullptr ? 0.5f * (L0[ci] + R0[ci]) : L0[ci];
                        };
                        for (int i = 0; i < avail; ++i) {
                            const double fPos = static_cast<double>(auditionCursor) + static_cast<double>(i) * audRatio;
                            const int64_t i1 = static_cast<int64_t>(fPos);
                            const float t = static_cast<float>(fPos - static_cast<double>(i1));
                            const float v0 = readAudMono(i1 - 1);
                            const float v1 = readAudMono(i1);
                            const float v2 = readAudMono(i1 + 1);
                            const float v3 = readAudMono(i1 + 2);
                            const float c0 = v1;
                            const float c1 = 0.5f * (v2 - v0);
                            const float c2 = v0 - 2.5f * v1 + 2.0f * v2 - 0.5f * v3;
                            const float c3 = 0.5f * (v3 - v0) + 1.5f * (v1 - v2);
                            dst[i] = ((c3 * t + c2) * t + c1) * t + c0;
                        }
                    }

                    // Silky raised-cosine fade-in & fade-out envelope so note audition never clicks
                    const int64_t startPos = activeSource->auditionStartSample.load(std::memory_order_relaxed);
                    const int fadeLen = std::min(256, std::max(32, auditionTotalLen / 8));
                    for (int i = 0; i < avail; ++i) {
                        const int64_t srcPosI = auditionCursor + static_cast<int64_t>(std::llround(i * audRatio));
                        const int64_t posFromStart = srcPosI - startPos;
                        const int64_t posFromEnd = auditionEnd - srcPosI;
                        float env = 1.0f;
                        if (posFromStart < fadeLen) {
                            const float u = static_cast<float>(std::max<int64_t>(0, posFromStart)) / static_cast<float>(fadeLen);
                            env *= 0.5f - 0.5f * std::cos(u * juce::MathConstants<float>::pi);
                        }
                        if (posFromEnd < fadeLen) {
                            const float u = static_cast<float>(std::max<int64_t>(0, posFromEnd)) / static_cast<float>(fadeLen);
                            env *= 0.5f - 0.5f * std::cos(u * juce::MathConstants<float>::pi);
                        }
                        dst[i] *= env;
                    }

                    if (activeAuditionMode == 2) {
                        activeSource->previewPlayheadSample.store(auditionCursor, std::memory_order_relaxed);
                        constexpr int kSubBlock = 64;
                        for (int off = 0; off < avail; off += kSubBlock) {
                            const int subLen = std::min(kSubBlock, avail - off);
                            float useShift = 0.0f;
                            float useFormant = 0.0f;
                            float useGain = 0.0f;
                            if (cachedNotes != nullptr && !localParams.bypassed) {
                                const int64_t subMid = auditionCursor + static_cast<int64_t>(std::llround((off + subLen * 0.5) * audRatio));
                                toneblob::OfflinePitchEngine::evaluateClipCorrectionAt(*cachedNotes, subMid, audSrcSr,
                                                                                       useShift, useFormant, useGain);
                            }
                            auditionEngine.process(dst + off, subLen, localParams, true, useShift, useFormant, useGain);
                        }
                    } else {
                        auditionEngine.process(dst, avail, localParams, true, auditionShift, auditionFormant, auditionGainDb);
                    }
                    lastAuditionSample = dst[avail - 1];

                    for (int ch = 0; ch < buffer.getNumChannels(); ++ch) {
                        buffer.addFrom(ch, 0, tempAuditionBuffer, 0, 0, avail);
                    }
                    const int64_t advanceSrc = static_cast<int64_t>(std::llround(
                        static_cast<double>((activeAuditionMode == 2 && avail < numSamples) ? numSamples : avail) * audRatio
                    ));
                    auditionCursor += std::max<int64_t>(1, advanceSrc);
                }
            }
        }
    }

    return true;
}

bool ToneBlobARADocumentController::doRestoreObjectsFromStream(juce::ARAInputStream& stream,
                                                               const juce::ARARestoreObjectsFilter* /*filter*/) noexcept {
    if (auto* doc = getDocument()) {
        for (auto* src : doc->getAudioSources()) {
            if (auto* tbSrc = dynamic_cast<ToneBlobARAAudioSource*>(src)) {
                tbSrc->readStateFromStream(stream);
            }
        }
    }
    return true;
}

bool ToneBlobARADocumentController::doStoreObjectsToStream(juce::ARAOutputStream& stream,
                                                           const juce::ARAStoreObjectsFilter* /*filter*/) noexcept {
    if (auto* doc = getDocument()) {
        for (auto* src : doc->getAudioSources()) {
            if (auto* tbSrc = dynamic_cast<ToneBlobARAAudioSource*>(src)) {
                tbSrc->writeStateToStream(stream);
            }
        }
    }
    return true;
}
