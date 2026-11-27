#pragma once
// One-octave keyboard: lit keys are target notes; click an in-scale key to switch it off/on.
#include <juce_audio_processors/juce_audio_processors.h>

namespace perde::ui {

class NoteKeyboard : public juce::Component,
                     public juce::SettableTooltipClient,
                     private juce::AudioProcessorValueTreeState::Listener {
public:
    explicit NoteKeyboard(juce::AudioProcessorValueTreeState& state);
    ~NoteKeyboard() override;
    void setCurrentPitchClass(int pc) { if (pc != current) { current = pc; repaint(); } }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    /** Bit i = pitch class i is in the selected key/scale. */
    uint16_t scaleMaskNow() const;

private:
    void parameterChanged(const juce::String&, float) override;
    juce::Rectangle<float> keyRect(int pc) const;
    static bool isBlack(int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
    juce::AudioProcessorValueTreeState& apvts;
    int current = -1;
};

} // namespace perde::ui
