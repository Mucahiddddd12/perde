#pragma once
// Scrolling graph of the sung pitch (grey) and the corrected pitch (amber) over the last few seconds.
#include <juce_gui_basics/juce_gui_basics.h>
#include <perde/Engine.h>

#include <vector>

namespace perde::ui {

class PitchGraph : public juce::Component {
public:
    PitchGraph();
    /** One analysis frame (about 1.5 ms apart). */
    void push(const Telemetry& t);
    /** Pitch classes allowed by the key/scale (bit i = pitch class i); drawn as bright grid lines. */
    void setAllowedMask(uint16_t m) { allowed = m; }
    /** Seconds per analysis frame, to label time. */
    void setFrameSeconds(double s) { frameSeconds = s; }
    void paint(juce::Graphics&) override;

private:
    struct Pt { float in, out; bool voiced; };
    std::vector<Pt> pts;
    size_t head = 0, count = 0;
    uint16_t allowed = 0xAB5;
    double frameSeconds = 0.0015;
    float centre = 60.0f;   // smoothed view centre (MIDI)
};

} // namespace perde::ui
