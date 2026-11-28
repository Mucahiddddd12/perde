#include "PluginProcessor.h"

#include "PluginEditor.h"

using namespace perde;

PerdeAudioProcessor::PerdeAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PerdeState", createParameterLayout()) {
    // A plausible value for hosts that ask before prepareToPlay; replaced once the rate is known.
    setLatencySamples(Engine::latencyFor(44100.0, VoiceType::Alto, QualityMode::Mix));
    startTimerHz(30);
}

PerdeAudioProcessor::~PerdeAudioProcessor() { stopTimer(); }

double PerdeAudioProcessor::getTailLengthSeconds() const {
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    return Engine::latencyFor(sr, VoiceType::Instrument, QualityMode::Mix) / sr + 0.05;
}

bool PerdeAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void PerdeAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const int channels = std::max(getTotalNumInputChannels(), getTotalNumOutputChannels());
    dsp.prepare(sampleRate, std::max(1, samplesPerBlock), std::max(1, channels));
    dsp.setParams(toEngineParams(apvts));
    pendingLatency.store(dsp.latencySamples());
    setLatencySamples(dsp.latencySamples());
    prepared = true;
}

void PerdeAudioProcessor::reset() {
    if (prepared) dsp.reset();
}

void PerdeAudioProcessor::handleMidi(const juce::MidiBuffer& midi) {
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) dsp.noteOn(m.getNoteNumber());
        else if (m.isNoteOff()) dsp.noteOff(m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) dsp.allNotesOff();
    }
}

void PerdeAudioProcessor::run(juce::AudioBuffer<float>& buffer, bool bypassed) {
    juce::ScopedNoDenormals noDenormals;
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    for (int c = inCh; c < outCh; ++c) buffer.clear(c, 0, buffer.getNumSamples());
    if (!prepared) return;
    EngineParams p = toEngineParams(params);
    if (bypassed) p.notes.amount = 0.0f;   // delayed, unprocessed signal keeps the reported latency
    dsp.setParams(p);
    pendingLatency.store(dsp.latencySamples());
    const int ch = std::min(inCh, buffer.getNumChannels());
    if (ch <= 0 || buffer.getNumSamples() <= 0) return;
    dsp.process(buffer.getArrayOfReadPointers(), buffer.getArrayOfWritePointers(), ch, buffer.getNumSamples());
}

void PerdeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    handleMidi(midi);
    run(buffer, false);
}

void PerdeAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    handleMidi(midi);
    run(buffer, true);
}

void PerdeAudioProcessor::updateHostLatency() {
    const int l = pendingLatency.load();
    if (prepared && l > 0 && l != getLatencySamples()) setLatencySamples(l);
}

void PerdeAudioProcessor::timerCallback() { updateHostLatency(); }

int PerdeAudioProcessor::getNumPrograms() { return static_cast<int>(factoryPresets().size()); }

void PerdeAudioProcessor::setCurrentProgram(int index) {
    const auto& presets = factoryPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return;
    currentProgram = index;
    const NoteLogicParams& n = presets[static_cast<size_t>(index)].params.notes;
    auto set = [this](const char* id, float plain) {
        if (auto* prm = apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(plain));
    };
    set(ids::speed, n.speedMs);
    set(ids::transition, n.transitionMs);
    set(ids::humanize, n.humanize * 100.0f);
    set(ids::amount, n.amount * 100.0f);
}

const juce::String PerdeAudioProcessor::getProgramName(int index) {
    const auto& presets = factoryPresets();
    if (index < 0 || index >= static_cast<int>(presets.size())) return {};
    return juce::String::fromUTF8(presets[static_cast<size_t>(index)].name);
}

void PerdeAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void PerdeAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType())) {
            auto tree = juce::ValueTree::fromXml(*xml);
            currentProgram = tree.getProperty("program", 0);
            apvts.replaceState(tree);
        }
}

juce::AudioProcessorEditor* PerdeAudioProcessor::createEditor() { return new PerdeAudioProcessorEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PerdeAudioProcessor(); }
