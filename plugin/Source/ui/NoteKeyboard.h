#pragma once
// One-octave keyboard: lit keys are target notes; click an in-scale key to switch it off/on.
#include <juce_audio_processors/juce_audio_processors.h>

namespace perde::ui {

class NoteKeyboard : public juce::Component,
                     public juce::SettableTooltipClient {
public:
    explicit NoteKeyboard(juce::AudioProcessorValueTreeState& state);
    void setCurrentPitchClass(int pc) { if (pc != current) { current = pc; repaint(); } }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    /** Bit i = pitch class i is in the selected key/scale. */
    uint16_t scaleMaskNow() const;
    /** Message thread (the editor's timer): repaints when key, scale or a switched-off note changed. */
    void syncWithParameters();

private:
    juce::Rectangle<float> keyRect(int pc) const;
    static bool isBlack(int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }
    juce::AudioProcessorValueTreeState& apvts;
    int current = -1;
    uint32_t shown = 0xffffffffu;   // key | scale << 4 | disabled << 12 as last painted
};

} // namespace perde::ui
