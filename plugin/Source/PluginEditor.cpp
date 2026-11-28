#include "PluginEditor.h"

#include <perde/Scale.h>

#include "Parameters.h"
#include "PluginProcessor.h"

using namespace juce;
using namespace perde;
using namespace perde::ui;

namespace {
const char* const kNoteNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

String noteName(float midi) {
    const int m = (int)std::lround(midi);
    return String(kNoteNames[((m % 12) + 12) % 12]) + String(m / 12 - 1);
}

void styleCaption(Label& l, const String& text, float size = 12.0f, Colour c = colours::textDim) {
    l.setText(text, dontSendNotification);
    l.setFont(Font(FontOptions(size)));
    l.setColour(Label::textColourId, c);
    l.setJustificationType(Justification::centredLeft);
}

void fill(ComboBox& box, const StringArray& items) {
    for (int i = 0; i < items.size(); ++i) box.addItem(items[i], i + 1);
}
} // namespace

// ---------------------------------------------------------------- Readout
void Readout::set(bool v, float in, float tg) {
    if (v == voiced && std::fabs(in - input) < 0.002f && std::fabs(tg - target) < 0.002f) return;
    voiced = v; input = in; target = tg;
    repaint();
}

void Readout::paint(Graphics& g) {
    auto b = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(b, 8.0f);
    b.reduce(10.0f, 6.0f);
    auto top = b.removeFromTop(16.0f);
    g.setFont(Font(FontOptions(11.0f)));
    g.setColour(colours::textDim);
    g.drawText(tr("ALGILANAN"), top.removeFromLeft(top.getWidth() * 0.5f), Justification::centredLeft);
    g.drawText(tr("HEDEF"), top, Justification::centredRight);
    auto names = b.removeFromTop(28.0f);
    g.setFont(Font(FontOptions(24.0f, Font::bold)));
    g.setColour(voiced ? colours::text : colours::textDim);
    g.drawText(voiced ? noteName(input) : String("-"), names.removeFromLeft(names.getWidth() * 0.5f), Justification::centredLeft);
    g.setColour(voiced ? colours::accent : colours::textDim);
    g.drawText(voiced ? noteName(target) : String("-"), names, Justification::centredRight);
    // deviation of the sung pitch from the target, +-50 cents
    auto meter = b.removeFromTop(16.0f).reduced(0.0f, 4.0f);
    g.setColour(colours::panelEdge);
    g.fillRoundedRectangle(meter, 3.0f);
    g.setColour(colours::textDim);
    g.drawVerticalLine((int)meter.getCentreX(), meter.getY() - 2.0f, meter.getBottom() + 2.0f);
    if (voiced) {
        const float cents = jlimit(-50.0f, 50.0f, (input - target) * 100.0f);
        const float x = meter.getCentreX() + cents / 50.0f * meter.getWidth() * 0.5f;
        g.setColour(std::fabs(cents) < 10.0f ? colours::good : std::fabs(cents) < 30.0f ? colours::accent : colours::warn);
        g.fillRoundedRectangle(x - 3.0f, meter.getY() - 3.0f, 6.0f, meter.getHeight() + 6.0f, 2.0f);
        g.setFont(Font(FontOptions(11.0f)));
        g.setColour(colours::textDim);
        const int c = roundToInt(cents);
        g.drawText((c > 0 ? "+" : "") + String(c) + " cent", b, Justification::centred);
    }
}

// ---------------------------------------------------------------- Content background
void PerdeAudioProcessorEditor::Content::paint(Graphics& g) {
    g.fillAll(colours::background);
    g.setColour(colours::panel);
    g.fillRoundedRectangle(16.0f, 376.0f, 868.0f, 132.0f, 8.0f);
    g.setColour(colours::panelEdge);
    g.drawHorizontalLine(58, 16.0f, 884.0f);
}

// ---------------------------------------------------------------- Editor
PerdeAudioProcessorEditor::PerdeAudioProcessorEditor(PerdeAudioProcessor& p)
    : AudioProcessorEditor(p), proc(p), keyboard(p.apvts) {
    setLookAndFeel(&lnf);
    addAndMakeVisible(content);

    styleCaption(title, "PERDE", 28.0f, colours::accent);
    title.setFont(Font(FontOptions(28.0f, Font::bold)));
    styleCaption(subtitle, tr("gerçek zamanlı vokal perde düzeltme"), 13.0f);
    styleCaption(presetLabel, tr("Hazır ayar"));
    styleCaption(voiceLabel, tr("Ses tipi"));
    styleCaption(modeLabel, tr("Mod"));
    styleCaption(keyLabel, tr("Ton"));
    styleCaption(scaleLabel, tr("Gam"));
    styleCaption(midiLabel, tr("MIDI"));
    styleCaption(refLabel, tr("A4 referansı"));
    styleCaption(latencyLabel, "", 12.0f);
    latencyLabel.setJustificationType(Justification::centredRight);
    for (auto* l : {&title, &subtitle, &presetLabel, &voiceLabel, &modeLabel, &keyLabel, &scaleLabel, &midiLabel, &refLabel, &latencyLabel})
        content.addAndMakeVisible(*l);

    // preset menu = host programs
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem(proc.getProgramName(i), i + 1);
    presetBox.setSelectedId(proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram(presetBox.getSelectedId() - 1); };

    fill(voiceBox, {tr("Soprano"), tr("Alto"), tr("Tenor"), tr("Kalın erkek"), tr("Enstrüman")});
    fill(modeBox, {tr("Kayıt (düşük gecikme)"), tr("Miks (en iyi kalite)")});
    fill(keyBox, StringArray(kNoteNames, 12));
    fill(scaleBox, {tr("Kromatik"), tr("Majör"), tr("Doğal minör"), tr("Harmonik minör"), tr("Melodik minör"),
                    tr("Majör pentatonik"), tr("Minör pentatonik"), tr("Blues"), tr("Dorian"), tr("Frigyen"),
                    tr("Lidyen"), tr("Miksolidyen"), tr("Lokriyen"), tr("Hicaz (Frigyen dominant)")});
    fill(midiBox, {tr("Kapalı"), tr("Hedef nota"), tr("Notalardan gam")});
    voiceBox.setTooltip(tr("Şarkıcının ses tipi: perde arama aralığını ve gecikmeyi belirler."));
    modeBox.setTooltip(tr("Kayıt: en düşük gecikme (kayıt sırasında dinlemek için). Miks: en iyi kalite, gecikmeyi FL Studio telafi eder."));
    midiBox.setTooltip(tr("Hedef nota: basılı MIDI notasına götürür. Notalardan gam: basılı notalar gamı belirler."));
    for (auto* b : {&presetBox, &voiceBox, &modeBox, &keyBox, &scaleBox, &midiBox}) content.addAndMakeVisible(*b);
    auto attachCombo = [this](const char* id, ComboBox& box) {
        comboAttachments.push_back(std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, id, box));
    };
    attachCombo(ids::voice, voiceBox);
    attachCombo(ids::mode, modeBox);
    attachCombo(ids::key, keyBox);
    attachCombo(ids::scale, scaleBox);
    attachCombo(ids::midiMode, midiBox);

    content.addAndMakeVisible(graph);
    content.addAndMakeVisible(keyboard);
    content.addAndMakeVisible(readout);
    keyboard.setTooltip(tr("Turuncu tuşlar hedef notalardır. Bir notayı kapatmak ya da açmak için tıkla."));

    auto setupKnob = [this](Knob& k, const char* id, const String& caption, const String& tip, std::function<String(double)> text) {
        k.slider.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle(Slider::TextBoxBelow, false, 90, 18);
        k.slider.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        k.slider.setTooltip(tip);
        k.attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, id, k.slider);
        k.slider.textFromValueFunction = std::move(text);
        k.slider.updateText();
        styleCaption(k.caption, caption, 13.0f, colours::text);
        k.caption.setJustificationType(Justification::centred);
        content.addAndMakeVisible(k.slider);
        content.addAndMakeVisible(k.caption);
    };
    setupKnob(speed, ids::speed, tr("Düzeltme hızı"), tr("0 ms: anında, robotik etki. Yükseldikçe doğal; vibrato korunur."),
              [](double v) { return v < 0.5 ? String(tr("anında")) : String(v, v < 10 ? 1 : 0) + " ms"; });
    setupKnob(transition, ids::transition, tr("Nota geçişi"), tr("Hedef nota değişince yeni notaya kayma süresi."),
              [](double v) { return String(v, v < 10 ? 1 : 0) + " ms"; });
    setupKnob(humanize, ids::humanize, tr("Humanize"), tr("Uzun tutulan notalarda düzeltmeyi yumuşatır."),
              [](double v) { return "%" + String(v, 0); });
    setupKnob(amount, ids::amount, tr("Miktar"), tr("Düzeltmenin ne kadarının uygulanacağı."),
              [](double v) { return "%" + String(v, 0); });

    reference.setSliderStyle(Slider::LinearHorizontal);
    reference.setTextBoxStyle(Slider::TextBoxRight, false, 64, 20);
    reference.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    refAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, ids::reference, reference);
    reference.textFromValueFunction = [](double v) { return String(v, 1) + " Hz"; };
    reference.updateText();
    content.addAndMakeVisible(reference);

    formant.setButtonText(tr("Formant koru"));
    formantAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, ids::formant, formant);
    content.addAndMakeVisible(formant);

    setResizable(true, true);
    setResizeLimits(720, 416, 1440, 832);
    getConstrainer()->setFixedAspectRatio((double)baseWidth / baseHeight);
    setSize(baseWidth, baseHeight);
    startTimerHz(60);
}

PerdeAudioProcessorEditor::~PerdeAudioProcessorEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void PerdeAudioProcessorEditor::paint(Graphics& g) { g.fillAll(colours::background); }

void PerdeAudioProcessorEditor::parentHierarchyChanged() { useWorkingRenderer(); }

void PerdeAudioProcessorEditor::useWorkingRenderer() {
#if JUCE_WINDOWS
    // Wine (Linux hosts via yabridge, and our own Wine tests) has no working DirectComposition, so
    // JUCE's Direct2D windows stay black there. Under Wine only, use JUCE's software renderer.
    static const bool underWine = [] {
        DynamicLibrary ntdll("ntdll.dll");
        return ntdll.getFunction("wine_get_version") != nullptr;
    }();
    if (underWine)
        if (auto* peer = getPeer()) {
            const auto engines = peer->getAvailableRenderingEngines();
            const int software = engines.indexOf("Software Renderer");
            if (software >= 0 && peer->getCurrentRenderingEngine() != software) peer->setCurrentRenderingEngine(software);
        }
#endif
}

void PerdeAudioProcessorEditor::resized() {
    content.setBounds(0, 0, baseWidth, baseHeight);
    content.setTransform(AffineTransform::scale((float)getWidth() / (float)baseWidth));
    layoutContent();
}

void PerdeAudioProcessorEditor::layoutContent() {
    title.setBounds(16, 8, 120, 34);
    subtitle.setBounds(18, 36, 260, 18);
    presetLabel.setBounds(318, 6, 160, 14);
    presetBox.setBounds(318, 22, 170, 28);
    voiceLabel.setBounds(500, 6, 150, 14);
    voiceBox.setBounds(500, 22, 150, 28);
    modeLabel.setBounds(662, 6, 222, 14);
    modeBox.setBounds(662, 22, 222, 28);

    graph.setBounds(16, 66, 868, 200);

    keyLabel.setBounds(16, 276, 90, 14);
    keyBox.setBounds(16, 292, 90, 28);
    scaleLabel.setBounds(116, 276, 196, 14);
    scaleBox.setBounds(116, 292, 196, 28);
    midiLabel.setBounds(16, 326, 90, 14);
    midiBox.setBounds(16, 342, 296, 26);
    keyboard.setBounds(326, 278, 330, 90);
    readout.setBounds(670, 278, 214, 90);

    const int knobW = 118, top = 382;
    Knob* knobs[] = {&speed, &transition, &humanize, &amount};
    for (int i = 0; i < 4; ++i) {
        const int x = 24 + i * (knobW + 10);
        knobs[i]->caption.setBounds(x, top, knobW, 18);
        knobs[i]->slider.setBounds(x + 4, top + 18, knobW - 8, 104);
    }
    formant.setBounds(560, 392, 200, 28);
    refLabel.setBounds(560, 432, 120, 14);
    reference.setBounds(556, 448, 316, 26);
    latencyLabel.setBounds(560, 480, 312, 20);
}

void PerdeAudioProcessorEditor::pumpTelemetry() {
    perde::Telemetry t;
    perde::Telemetry last;
    bool any = false;
    while (proc.engine().popTelemetry(t)) {
        graph.push(t);
        last = t;
        any = true;
    }
    if (any) {
        readout.set(last.voiced, last.inputMidi, last.targetMidi);
        keyboard.setCurrentPitchClass(last.voiced ? (((int)std::lround(last.targetMidi) % 12) + 12) % 12 : -1);
        graph.repaint();
    }
}

void PerdeAudioProcessorEditor::timerCallback() { refresh(); }

void PerdeAudioProcessorEditor::refresh() {
    useWorkingRenderer();   // the window's peer may appear after the editor is added
    pumpTelemetry();
    keyboard.syncWithParameters();   // host automation / preset loads repaint the keys here
    // graph grid follows the target notes (scale minus switched-off notes)
    uint16_t mask = keyboard.scaleMaskNow();
    for (int pc = 0; pc < 12; ++pc)
        if (proc.apvts.getRawParameterValue(ids::disable(pc))->load() > 0.5f) mask = (uint16_t)(mask & ~(1u << pc));
    graph.setAllowedMask(mask);
    const bool mix = proc.apvts.getRawParameterValue(ids::mode)->load() > 0.5f;
    formant.setEnabled(mix);
    formant.setTooltip(mix ? tr("Perde değişirken ses rengini (formantları) korur.")
                           : tr("Kayıt modunda formant koruma yok: düzeltme küçükken fark edilmez. En iyi kalite için Miks modu."));
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0;
    latencyLabel.setText(tr("Gecikme: ") + String(1000.0 * proc.getLatencySamples() / sr, 1) + " ms", dontSendNotification);
}
