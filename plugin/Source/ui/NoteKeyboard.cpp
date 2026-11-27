#include "NoteKeyboard.h"

#include <perde/Scale.h>

#include "../Parameters.h"
#include "PerdeLookAndFeel.h"

namespace perde::ui {
using namespace juce;

NoteKeyboard::NoteKeyboard(AudioProcessorValueTreeState& s) : apvts(s) {
    apvts.addParameterListener(ids::key, this);
    apvts.addParameterListener(ids::scale, this);
    for (int pc = 0; pc < 12; ++pc) apvts.addParameterListener(ids::disable(pc), this);
}

NoteKeyboard::~NoteKeyboard() {
    apvts.removeParameterListener(ids::key, this);
    apvts.removeParameterListener(ids::scale, this);
    for (int pc = 0; pc < 12; ++pc) apvts.removeParameterListener(ids::disable(pc), this);
}

void NoteKeyboard::parameterChanged(const String&, float) {
    MessageManager::callAsync([safe = Component::SafePointer<NoteKeyboard>(this)] { if (safe) safe->repaint(); });
}

uint16_t NoteKeyboard::scaleMaskNow() const {
    const int key = (int)apvts.getRawParameterValue(ids::key)->load();
    const int sc = (int)apvts.getRawParameterValue(ids::scale)->load();
    return scaleMask(key, static_cast<ScaleType>(jlimit(0, (int)ScaleType::Count - 1, sc)));
}

Rectangle<float> NoteKeyboard::keyRect(int pc) const {
    static const int whiteIndex[] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    static const float blackPos[] = {0, 1.0f, 0, 2.0f, 0, 0, 4.0f, 0, 5.0f, 0, 6.0f, 0};
    const auto b = getLocalBounds().toFloat();
    const float ww = b.getWidth() / 7.0f;
    if (!isBlack(pc)) return {b.getX() + whiteIndex[pc] * ww + 1.0f, b.getY(), ww - 2.0f, b.getHeight()};
    const float bw = ww * 0.62f;
    return {b.getX() + blackPos[pc] * ww - bw * 0.5f, b.getY(), bw, b.getHeight() * 0.6f};
}

void NoteKeyboard::paint(Graphics& g) {
    const uint16_t mask = scaleMaskNow();
    static const char* const names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    auto drawKey = [&](int pc) {
        const auto r = keyRect(pc);
        const bool inScale = (mask >> pc) & 1;
        const bool off = apvts.getRawParameterValue(ids::disable(pc))->load() > 0.5f;
        const bool target = inScale && !off;
        Colour fill = isBlack(pc) ? Colour(0xff0c0d10) : Colour(0xff262b34);
        if (target) fill = isBlack(pc) ? colours::accent.darker(0.35f) : colours::accent;
        if (pc == current && target) fill = fill.brighter(0.35f);
        g.setColour(fill);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(colours::background);
        g.drawRoundedRectangle(r, 4.0f, 1.0f);
        g.setColour(target ? colours::background : colours::textDim);
        g.setFont(Font(FontOptions(isBlack(pc) ? 10.0f : 12.0f, Font::bold)));
        g.drawText(names[pc], r.withTrimmedTop(r.getHeight() - 18.0f), Justification::centred);
        if (inScale && off) {   // switched off by the user
            g.setColour(colours::warn);
            g.drawLine(r.getX() + 5, r.getY() + 5, r.getRight() - 5, r.getBottom() - 22, 2.0f);
        }
    };
    for (int pc = 0; pc < 12; ++pc) if (!isBlack(pc)) drawKey(pc);
    for (int pc = 0; pc < 12; ++pc) if (isBlack(pc)) drawKey(pc);
}

void NoteKeyboard::mouseDown(const MouseEvent& e) {
    int hit = -1;
    for (int pc = 0; pc < 12; ++pc) if (isBlack(pc) && keyRect(pc).contains(e.position)) hit = pc;
    if (hit < 0) for (int pc = 0; pc < 12; ++pc) if (!isBlack(pc) && keyRect(pc).contains(e.position)) hit = pc;
    if (hit < 0 || !((scaleMaskNow() >> hit) & 1)) return;   // only in-scale notes can be switched
    if (auto* p = apvts.getParameter(ids::disable(hit))) {
        const bool off = p->getValue() > 0.5f;
        p->beginChangeGesture();
        p->setValueNotifyingHost(off ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
    repaint();
}

} // namespace perde::ui
