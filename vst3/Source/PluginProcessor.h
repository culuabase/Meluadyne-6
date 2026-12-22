#pragma once
#include <atomic>
#include <JuceHeader.h>
#include "PitchEngine.h"
#include "AraDocument.h"

class ToneBlobAudioProcessor : public juce::AudioProcessor,
                               public juce::AudioProcessorARAExtension {
public:
    ToneBlobAudioProcessor();
    ~ToneBlobAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.08; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    toneblob::PitchParams readPitchParams() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    toneblob::OfflinePitchEngine pitchEngine;

    std::atomic<bool> editorBypassed { false };
    std::atomic<bool> editorSnapToScale { true };
    std::atomic<bool> editorDarkMode { false };
    std::atomic<int> algorithmMode { 0 }; // 0=Melodic, 1=Universal, 2=Percussive

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToneBlobAudioProcessor)
};
