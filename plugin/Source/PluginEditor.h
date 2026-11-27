#pragma once
// Perde editor: preset / voice / mode, pitch graph, key + scale + note keyboard, retune controls, readout.
#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <vector>

#include "ui/NoteKeyboard.h"
#include "ui/PerdeLookAndFeel.h"
#include "ui/PitchGraph.h"

class PerdeAudioProcessor;

namespace perde::ui {
/** Detected note, deviation needle (+-50 cents) and target note. */
class Readout : public juce::Component {
public:
    void set(bool voiced, float inputMidi, float targetMidi);
    void paint(juce::Graphics&) override;
private:
    bool voiced = false;
    float input = 0, target = 0;
};
} // namespace perde::ui

class PerdeAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit PerdeAudioProcessorEditor(PerdeAudioProcessor& p);
    ~PerdeAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    /** Pulls analysis frames from the engine into the graph and readout (the 60 Hz timer calls this). */
    void pumpTelemetry();
    /** The periodic refresh (telemetry, grid, formant switch, latency label); the 60 Hz timer calls it. */
    void refresh();

    static constexpr int baseWidth = 900, baseHeight = 520;

private:
    void timerCallback() override;
    void layoutContent();
    void useWorkingRenderer();

    struct Content : juce::Component {
        void paint(juce::Graphics&) override;
    };
    struct Knob {
        juce::Slider slider;
        juce::Label caption;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    PerdeAudioProcessor& proc;
    perde::ui::PerdeLookAndFeel lnf;
    Content content;
    juce::Label title, subtitle, presetLabel, voiceLabel, modeLabel, keyLabel, scaleLabel, midiLabel, refLabel, latencyLabel;
    juce::ComboBox presetBox, voiceBox, modeBox, keyBox, scaleBox, midiBox;
    perde::ui::PitchGraph graph;
    perde::ui::NoteKeyboard keyboard;
    perde::ui::Readout readout;
    Knob speed, transition, humanize, amount;
    juce::Slider reference;
    juce::ToggleButton formant;
    juce::TooltipWindow tooltips{this, 600};
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> refAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> formantAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PerdeAudioProcessorEditor)
};
