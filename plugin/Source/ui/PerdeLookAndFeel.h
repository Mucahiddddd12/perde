#pragma once
// Perde's own dark look: palette, rotary knobs, combo boxes, toggles.
#include <juce_gui_basics/juce_gui_basics.h>

namespace perde::ui {

namespace colours {
inline const juce::Colour background{0xff111317};
inline const juce::Colour panel{0xff1a1e25};
inline const juce::Colour panelEdge{0xff2a303a};
inline const juce::Colour text{0xffe6e8ec};
inline const juce::Colour textDim{0xff8a93a3};
inline const juce::Colour accent{0xfff2a33a};      // amber: corrected pitch, active controls
inline const juce::Colour accentDim{0xff6b4a1c};
inline const juce::Colour input{0xff7f8796};       // grey: sung pitch
inline const juce::Colour good{0xff4fc28a};
inline const juce::Colour warn{0xffe0604f};
} // namespace colours

/** UTF-8 literal to juce::String (Turkish labels). */
inline juce::String tr(const char* utf8) { return juce::String::fromUTF8(utf8); }

class PerdeLookAndFeel : public juce::LookAndFeel_V4 {
public:
    PerdeLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
};

} // namespace perde::ui
