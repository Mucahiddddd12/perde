#include "PerdeLookAndFeel.h"

namespace perde::ui {
using namespace juce;

PerdeLookAndFeel::PerdeLookAndFeel() {
    setColour(ResizableWindow::backgroundColourId, colours::background);
    setColour(ComboBox::backgroundColourId, colours::panel);
    setColour(ComboBox::textColourId, colours::text);
    setColour(ComboBox::outlineColourId, colours::panelEdge);
    setColour(ComboBox::arrowColourId, colours::accent);
    setColour(PopupMenu::backgroundColourId, colours::panel);
    setColour(PopupMenu::textColourId, colours::text);
    setColour(PopupMenu::highlightedBackgroundColourId, colours::accentDim);
    setColour(PopupMenu::highlightedTextColourId, colours::text);
    setColour(Label::textColourId, colours::text);
    setColour(Slider::textBoxTextColourId, colours::text);
    setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour(TooltipWindow::backgroundColourId, colours::panel);
    setColour(TooltipWindow::textColourId, colours::text);
}

void PerdeLookAndFeel::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s) {
    const auto b = Rectangle<float>((float)x, (float)y, (float)w, (float)h).reduced(6.0f);
    const float r = jmin(b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = start + pos * (end - start);
    const float track = jmax(3.0f, r * 0.12f);
    Path bg;
    bg.addCentredArc(c.x, c.y, r - track, r - track, 0.0f, start, end, true);
    g.setColour(colours::panelEdge);
    g.strokePath(bg, PathStrokeType(track, PathStrokeType::curved, PathStrokeType::rounded));
    Path val;
    val.addCentredArc(c.x, c.y, r - track, r - track, 0.0f, start, angle, true);
    g.setColour(s.isEnabled() ? colours::accent : colours::textDim);
    g.strokePath(val, PathStrokeType(track, PathStrokeType::curved, PathStrokeType::rounded));
    const float knobR = r - track * 2.4f;
    g.setColour(colours::panel.brighter(0.08f));
    g.fillEllipse(c.x - knobR, c.y - knobR, knobR * 2, knobR * 2);
    g.setColour(colours::panelEdge.brighter(0.2f));
    g.drawEllipse(c.x - knobR, c.y - knobR, knobR * 2, knobR * 2, 1.0f);
    const Point<float> tip = c.getPointOnCircumference(knobR * 0.82f, angle);
    const Point<float> base = c.getPointOnCircumference(knobR * 0.35f, angle);
    g.setColour(colours::text);
    g.drawLine({base, tip}, jmax(2.0f, r * 0.07f));
}

void PerdeLookAndFeel::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box) {
    const auto b = Rectangle<float>(0, 0, (float)w, (float)h).reduced(0.5f);
    g.setColour(box.findColour(ComboBox::backgroundColourId));
    g.fillRoundedRectangle(b, 5.0f);
    g.setColour(box.findColour(ComboBox::outlineColourId));
    g.drawRoundedRectangle(b, 5.0f, 1.0f);
    Path arrow;
    const float ax = (float)w - 14.0f, ay = (float)h * 0.5f;
    arrow.addTriangle(ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.5f);
    g.setColour(box.findColour(ComboBox::arrowColourId).withAlpha(box.isEnabled() ? 1.0f : 0.4f));
    g.fillPath(arrow);
}

Font PerdeLookAndFeel::getComboBoxFont(ComboBox&) { return Font(FontOptions(14.0f)); }
Font PerdeLookAndFeel::getPopupMenuFont() { return Font(FontOptions(14.0f)); }

void PerdeLookAndFeel::drawToggleButton(Graphics& g, ToggleButton& b, bool highlighted, bool) {
    const auto area = b.getLocalBounds().toFloat();
    const auto pill = area.removeFromLeft(38.0f).withSizeKeepingCentre(34.0f, 18.0f);
    const bool on = b.getToggleState();
    g.setColour(on ? (b.isEnabled() ? colours::accent : colours::textDim) : colours::panelEdge);
    g.fillRoundedRectangle(pill, 9.0f);
    const float d = 14.0f;
    const float cx = on ? pill.getRight() - d * 0.5f - 2.0f : pill.getX() + d * 0.5f + 2.0f;
    g.setColour(highlighted ? Colours::white : colours::text);
    g.fillEllipse(cx - d * 0.5f, pill.getCentreY() - d * 0.5f, d, d);
    g.setColour(b.isEnabled() ? colours::text : colours::textDim);
    g.setFont(Font(FontOptions(14.0f)));
    g.drawFittedText(b.getButtonText(), area.toNearestInt().withTrimmedLeft(6), Justification::centredLeft, 2);
}

void PerdeLookAndFeel::drawLinearSlider(Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                        Slider::SliderStyle, Slider& s) {
    const float cy = (float)y + (float)h * 0.5f;
    g.setColour(colours::panelEdge);
    g.fillRoundedRectangle((float)x, cy - 2.0f, (float)w, 4.0f, 2.0f);
    g.setColour(s.isEnabled() ? colours::accent : colours::textDim);
    g.fillRoundedRectangle((float)x, cy - 2.0f, pos - (float)x, 4.0f, 2.0f);
    g.setColour(colours::text);
    g.fillEllipse(pos - 6.0f, cy - 6.0f, 12.0f, 12.0f);
}

Label* PerdeLookAndFeel::createSliderTextBox(Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(Font(FontOptions(13.0f)));
    l->setColour(Label::textColourId, colours::textDim);
    l->setColour(Label::backgroundColourId, Colours::transparentBlack);
    l->setColour(Label::outlineColourId, Colours::transparentBlack);
    return l;
}

} // namespace perde::ui
