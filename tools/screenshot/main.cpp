// perde_screenshot: renders the editor off-screen with real analysis data and writes PNGs.
// Usage: perde_screenshot OUT_DIR   (run under xvfb-run on a headless machine)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <cstdio>
#include <vector>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "support/SignalGen.h"

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir(argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1])
                                     : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();

    PerdeAudioProcessor proc;
    proc.setCurrentProgram(2);   // "Pop Sıkı"
    if (auto* k = proc.apvts.getParameter(perde::ids::key)) k->setValueNotifyingHost(k->convertTo0to1(9));   // A
    if (auto* s = proc.apvts.getParameter(perde::ids::scale)) s->setValueNotifyingHost(s->convertTo0to1(2)); // natural minor
    if (auto* d = proc.apvts.getParameter(perde::ids::disable(7))) d->setValueNotifyingHost(1.0f);           // G off
    const double sr = 48000;
    proc.setRateAndBufferSizeDetails(sr, 512);   // what a host does before prepareToPlay
    proc.prepareToPlay(sr, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto* editor = dynamic_cast<PerdeAudioProcessorEditor*>(ed.get());

    // a sung phrase: A3 with vibrato, a scoop up to C4, slightly flat E4
    perde::test::VowelSpec spec;
    spec.f0Points = {{0.0, 218.0}, {1.6, 222.0}, {1.75, 258.0}, {3.2, 262.0}, {3.3, 324.0}, {5.0, 326.0}};
    spec.seconds = 5.0;
    spec.vibratoHz = 5.5;
    spec.vibratoCents = 35;
    spec.jitter = 0.003;
    spec.shimmer = 0.02;
    const auto x = perde::test::vowel(sr, spec);
    juce::AudioBuffer<float> buf(2, 512);
    for (size_t pos = 0; pos + 512 <= x.size(); pos += 512) {
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x.data() + pos, 512);
        juce::MidiBuffer midi;
        proc.processBlock(buf, midi);
        if (editor) editor->pumpTelemetry();
    }
    proc.updateHostLatency();

    auto shoot = [&](int w, int h, const char* name) {
        ed->setSize(w, h);
        ed->resized();
        if (editor) editor->refresh();   // what the editor's 60 Hz timer does
        const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        juce::File f = outDir.getChildFile(name);
        f.deleteFile();
        juce::FileOutputStream out(f);
        juce::PNGImageFormat png;
        if (!out.openedOk() || !png.writeImageToStream(img, out)) { std::fprintf(stderr, "cannot write %s\n", name); return false; }
        std::printf("wrote %s (%dx%d)\n", f.getFullPathName().toRawUTF8(), w, h);
        return true;
    };
    const bool ok = shoot(900, 520, "editor.png") && shoot(720, 416, "editor-small.png");
    ed.reset();
    return ok ? 0 : 1;
}
