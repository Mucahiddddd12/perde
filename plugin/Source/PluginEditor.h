#pragma once
// Temporary editor (replaced by the full Perde UI).
#include <juce_audio_processors/juce_audio_processors.h>

class PerdeAudioProcessor;

class PerdeAudioProcessorEditor : public juce::GenericAudioProcessorEditor {
public:
    explicit PerdeAudioProcessorEditor(PerdeAudioProcessor& p);
};
