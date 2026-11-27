#pragma once
// Plugin parameters (IDs are stable: they are saved in FL Studio projects).
#include <juce_audio_processors/juce_audio_processors.h>
#include <perde/Engine.h>

namespace perde::ids {
inline constexpr const char* key = "key";
inline constexpr const char* scale = "scale";
inline constexpr const char* speed = "speed";
inline constexpr const char* transition = "transition";
inline constexpr const char* humanize = "humanize";
inline constexpr const char* amount = "amount";
inline constexpr const char* formant = "formant";
inline constexpr const char* voice = "voice";
inline constexpr const char* mode = "mode";
inline constexpr const char* reference = "reference";
inline constexpr const char* midiMode = "midiMode";
/** "disable_0" .. "disable_11": pitch class switched off (0 = C). */
juce::String disable(int pitchClass);
} // namespace perde::ids

namespace perde {

/** The full parameter layout. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Reads the current parameter values into engine parameters. Real-time safe. */
EngineParams toEngineParams(const juce::AudioProcessorValueTreeState& state);

/** Note names C .. B and the scale / voice / mode / MIDI-mode choice lists (as shown in the host). */
const juce::StringArray& keyNames();
const juce::StringArray& scaleNames();
const juce::StringArray& voiceNames();
const juce::StringArray& modeNames();
const juce::StringArray& midiModeNames();

} // namespace perde
