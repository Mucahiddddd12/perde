#include "PitchGraph.h"

#include "PerdeLookAndFeel.h"

namespace perde::ui {
using namespace juce;

namespace {
constexpr size_t kCapacity = 4096;          // about 6 s of frames
constexpr float kSpan = 14.0f;              // semitones shown
const char* const kNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
} // namespace

PitchGraph::PitchGraph() : pts(kCapacity) { setOpaque(true); }

void PitchGraph::push(const Telemetry& t) {
    pts[head] = {t.inputMidi, t.outputMidi, t.voiced};
    head = (head + 1) % kCapacity;
    count = std::min(count + 1, kCapacity);
    if (t.voiced && std::isfinite(t.inputMidi)) centre += (t.inputMidi - centre) * 0.002f;
}

void PitchGraph::paint(Graphics& g) {
    const auto b = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(b, 8.0f);
    auto plot = b.reduced(8.0f).withTrimmedLeft(34.0f);
    const float lo = centre - kSpan * 0.5f, hi = centre + kSpan * 0.5f;
    auto yOf = [&](float midi) { return jmap(midi, lo, hi, plot.getBottom(), plot.getY()); };

    g.setFont(Font(FontOptions(11.0f)));
    for (int m = (int)std::floor(lo); m <= (int)std::ceil(hi); ++m) {
        if (m < lo || m > hi) continue;
        const int pc = ((m % 12) + 12) % 12;
        const bool on = (allowed >> pc) & 1;
        const float y = yOf((float)m);
        g.setColour(on ? colours::panelEdge.brighter(0.35f) : colours::panelEdge.withAlpha(0.45f));
        g.drawHorizontalLine((int)y, plot.getX(), plot.getRight());
        if (on) {
            g.setColour(colours::textDim);
            g.drawText(String(kNames[pc]) + String(m / 12 - 1), Rectangle<float>(b.getX() + 4, y - 7, 36, 14), Justification::centredLeft);
        }
    }

    const size_t n = count;
    if (n < 2) return;
    const float dx = plot.getWidth() / (float)(kCapacity - 1);
    auto drawLine = [&](bool output, Colour c, float thickness) {
        Path p;
        bool open = false;
        for (size_t i = 0; i < n; ++i) {
            const Pt& q = pts[(head + kCapacity - n + i) % kCapacity];
            const float v = output ? q.out : q.in;
            if (!q.voiced || !std::isfinite(v) || v < lo - 2 || v > hi + 2) { open = false; continue; }
            const float x = plot.getRight() - (float)(n - 1 - i) * dx;
            const float y = jlimit(plot.getY(), plot.getBottom(), yOf(v));
            if (!open) { p.startNewSubPath(x, y); open = true; } else p.lineTo(x, y);
        }
        g.setColour(c);
        g.strokePath(p, PathStrokeType(thickness, PathStrokeType::curved, PathStrokeType::rounded));
    };
    drawLine(false, colours::input, 1.4f);
    drawLine(true, colours::accent, 2.2f);
}

} // namespace perde::ui
