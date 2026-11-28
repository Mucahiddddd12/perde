#include "Parameters.h"

namespace perde {

juce::String ids::disable(int pc) { return "disable_" + juce::String(pc); }

const juce::StringArray& keyNames() {
    static const juce::StringArray k{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return k;
}
const juce::StringArray& scaleNames() {
    static const juce::StringArray s = [] {
        juce::StringArray a;
        for (int i = 0; i < static_cast<int>(ScaleType::Count); ++i) a.add(scaleName(static_cast<ScaleType>(i)));
        return a;
    }();
    return s;
}
const juce::StringArray& voiceNames() {
    static const juce::StringArray v{"Soprano", "Alto", "Tenor", "Low Male", "Instrument"};
    return v;
}
const juce::StringArray& modeNames() {
    static const juce::StringArray m{"Tracking (low latency)", "Mix (best quality)"};
    return m;
}
const juce::StringArray& midiModeNames() {
    static const juce::StringArray m{"Off", "Target note", "Scale from notes"};
    return m;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const NoteLogicParams d;   // defaults = "Doğal"
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{ids::key, 1}, "Key", keyNames(), 0));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{ids::scale, 1}, "Scale", scaleNames(), static_cast<int>(ScaleType::Major)));
    NormalisableRange<float> speedRange(0.0f, 400.0f, 0.1f);
    speedRange.setSkewForCentre(60.0f);
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids::speed, 1}, "Retune Speed", speedRange, d.speedMs,
                                                AudioParameterFloatAttributes().withLabel("ms")));
    NormalisableRange<float> trRange(0.0f, 300.0f, 0.1f);
    trRange.setSkewForCentre(50.0f);
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids::transition, 1}, "Note Transition", trRange, d.transitionMs,
                                                AudioParameterFloatAttributes().withLabel("ms")));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids::humanize, 1}, "Humanize", NormalisableRange<float>(0.0f, 100.0f, 0.1f),
                                                d.humanize * 100.0f, AudioParameterFloatAttributes().withLabel("%")));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids::amount, 1}, "Amount", NormalisableRange<float>(0.0f, 100.0f, 0.1f),
                                                d.amount * 100.0f, AudioParameterFloatAttributes().withLabel("%")));
    l.add(std::make_unique<AudioParameterBool>(ParameterID{ids::formant, 1}, "Formant Preserve", true));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{ids::voice, 1}, "Voice", voiceNames(), static_cast<int>(VoiceType::Alto)));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{ids::mode, 1}, "Mode", modeNames(), static_cast<int>(QualityMode::Mix)));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID{ids::reference, 1}, "A4 Reference", NormalisableRange<float>(430.0f, 450.0f, 0.1f),
                                                440.0f, AudioParameterFloatAttributes().withLabel("Hz")));
    l.add(std::make_unique<AudioParameterChoice>(ParameterID{ids::midiMode, 1}, "MIDI Mode", midiModeNames(), 0));
    for (int pc = 0; pc < 12; ++pc)
        l.add(std::make_unique<AudioParameterBool>(ParameterID{ids::disable(pc), 1}, "Note " + keyNames()[pc] + " Off", false));
    return l;
}

ParameterPointers::ParameterPointers(const juce::AudioProcessorValueTreeState& s) {
    auto get = [&](const juce::String& id) {
        auto* v = s.getRawParameterValue(id);
        jassert(v != nullptr);
        return v;
    };
    key = get(ids::key); scale = get(ids::scale); speed = get(ids::speed); transition = get(ids::transition);
    humanize = get(ids::humanize); amount = get(ids::amount); formant = get(ids::formant); voice = get(ids::voice);
    mode = get(ids::mode); reference = get(ids::reference); midiMode = get(ids::midiMode);
    for (int pc = 0; pc < 12; ++pc) disable[pc] = get(ids::disable(pc));
}

EngineParams toEngineParams(const ParameterPointers& q) {
    EngineParams p;
    p.notes.key = juce::jlimit(0, 11, static_cast<int>(q.key->load()));
    p.notes.scale = static_cast<ScaleType>(juce::jlimit(0, static_cast<int>(ScaleType::Count) - 1, static_cast<int>(q.scale->load())));
    p.notes.speedMs = q.speed->load();
    p.notes.transitionMs = q.transition->load();
    p.notes.humanize = q.humanize->load() / 100.0f;
    p.notes.amount = q.amount->load() / 100.0f;
    p.notes.referenceHz = q.reference->load();
    p.notes.midiMode = static_cast<MidiMode>(juce::jlimit(0, 2, static_cast<int>(q.midiMode->load())));
    uint16_t mask = 0;
    for (int pc = 0; pc < 12; ++pc)
        if (q.disable[pc]->load() > 0.5f) mask = static_cast<uint16_t>(mask | (1u << pc));
    p.notes.disabledMask = mask;
    p.voice = static_cast<VoiceType>(juce::jlimit(0, 4, static_cast<int>(q.voice->load())));
    p.mode = static_cast<QualityMode>(juce::jlimit(0, 1, static_cast<int>(q.mode->load())));
    p.formantPreserve = q.formant->load() > 0.5f;
    return p;
}

EngineParams toEngineParams(const juce::AudioProcessorValueTreeState& s) { return toEngineParams(ParameterPointers(s)); }

} // namespace perde
