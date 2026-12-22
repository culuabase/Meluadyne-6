#include "PluginProcessor.h"
#include "PluginEditor.h"

ToneBlobAudioProcessor::ToneBlobAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout ToneBlobAudioProcessor::createParameterLayout() {
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back(std::make_unique<juce::AudioParameterChoice>("key", "Key", juce::StringArray{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>("scale", "Scale", juce::StringArray{"Chromatic","Major","Minor","Pentatonic Maj","Pentatonic Min","Harmonic Min","Dorian"}, 1));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("center", "Pitch Center", 0.0f, 100.0f, 85.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("drift", "Pitch Drift", 0.0f, 100.0f, 65.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("formant", "Formant Shift", -12.0f, 12.0f, 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("retune", "Retune Speed (ms)", 5.0f, 120.0f, 25.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("mix", "Dry / Wet", 0.0f, 100.0f, 100.0f));
    return { params.begin(), params.end() };
}

toneblob::PitchParams ToneBlobAudioProcessor::readPitchParams() const noexcept {
    toneblob::PitchParams p;
    p.keyRoot = static_cast<int>(*apvts.getRawParameterValue("key"));
    p.scale = static_cast<toneblob::ScaleType>(static_cast<int>(*apvts.getRawParameterValue("scale")));
    p.pitchCenter = *apvts.getRawParameterValue("center") / 100.0f;
    p.pitchDrift = *apvts.getRawParameterValue("drift") / 100.0f;
    p.formantShift = *apvts.getRawParameterValue("formant");
    p.retuneMs = *apvts.getRawParameterValue("retune");
    p.mix = *apvts.getRawParameterValue("mix") / 100.0f;
    p.bypassed = editorBypassed.load(std::memory_order_relaxed);
    return p;
}

void ToneBlobAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    pitchEngine.prepare(sampleRate, samplesPerBlock);
    setLatencySamples(pitchEngine.getLatencySamples());
    prepareToPlayForARA(sampleRate, samplesPerBlock, getMainBusNumOutputChannels(), getProcessingPrecision());
}

void ToneBlobAudioProcessor::releaseResources() {
    pitchEngine.reset();
    releaseResourcesForARA();
}

bool ToneBlobAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
        || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ToneBlobAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const auto params = readPitchParams();

    if (auto* renderer = dynamic_cast<ToneBlobARAPlaybackRenderer*>(getPlaybackRenderer())) {
        renderer->setGlobalParams(params);
    }

    if (isBoundToARA()) {
        processBlockForARA(buffer,
                           isNonRealtime() ? juce::AudioProcessor::Realtime::no
                                           : juce::AudioProcessor::Realtime::yes,
                           getPlayHead());
        return;
    }

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() > 0) {
        pitchEngine.process(buffer.getWritePointer(0), numSamples, params);
        for (int ch = 1; ch < buffer.getNumChannels(); ++ch) {
            buffer.copyFrom(ch, 0, buffer, 0, 0, numSamples);
        }
    }
}

juce::AudioProcessorEditor* ToneBlobAudioProcessor::createEditor() {
    return new ToneBlobAudioProcessorEditor(*this);
}

void ToneBlobAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("editorBypassed", editorBypassed.load(std::memory_order_relaxed), nullptr);
    state.setProperty("editorSnapToScale", editorSnapToScale.load(std::memory_order_relaxed), nullptr);
    state.setProperty("editorDarkMode", editorDarkMode.load(std::memory_order_relaxed), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void ToneBlobAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType())) {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        editorBypassed.store(static_cast<bool>(vt.getProperty("editorBypassed", false)), std::memory_order_relaxed);
        editorSnapToScale.store(static_cast<bool>(vt.getProperty("editorSnapToScale", true)), std::memory_order_relaxed);
        editorDarkMode.store(static_cast<bool>(vt.getProperty("editorDarkMode", false)), std::memory_order_relaxed);
        apvts.replaceState(vt);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new ToneBlobAudioProcessor();
}

const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory() {
    return juce::ARADocumentControllerSpecialisation::createARAFactory<ToneBlobARADocumentController>();
}
