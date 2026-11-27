#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

#include "PluginProcessor.h"
#include "Parameters.h"
#include "support/Analysis.h"
#include "support/SignalGen.h"

using namespace perde;

namespace {
struct Juce { juce::ScopedJuceInitialiser_GUI init; };

void setParam(PerdeAudioProcessor& p, const juce::String& id, float plainValue) {
    auto* prm = p.apvts.getParameter(id);
    REQUIRE(prm != nullptr);
    prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
}

void processSignal(PerdeAudioProcessor& p, const std::vector<float>& x, std::vector<float>& out, int block, juce::MidiBuffer* firstMidi = nullptr) {
    out.assign(x.size(), 0.0f);
    juce::AudioBuffer<float> buf(2, block);
    for (size_t pos = 0; pos < x.size(); pos += (size_t)block) {
        const int n = (int)std::min<size_t>((size_t)block, x.size() - pos);
        buf.setSize(2, n, false, false, true);
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x.data() + pos, n);
        juce::MidiBuffer midi;
        if (pos == 0 && firstMidi) midi = *firstMidi;
        p.processBlock(buf, midi);
        std::copy(buf.getReadPointer(0), buf.getReadPointer(0) + n, out.begin() + (long)pos);
    }
}
} // namespace

TEST_CASE("plugin: state round trip", "[plugin]") {
    Juce j;
    PerdeAudioProcessor a;
    setParam(a, ids::key, 5); setParam(a, ids::scale, 3); setParam(a, ids::speed, 123.0f); setParam(a, ids::transition, 77.0f);
    setParam(a, ids::humanize, 42.0f); setParam(a, ids::amount, 55.0f); setParam(a, ids::formant, 0.0f);
    setParam(a, ids::voice, 3); setParam(a, ids::mode, 0); setParam(a, ids::reference, 442.0f); setParam(a, ids::midiMode, 2);
    setParam(a, ids::disable(4), 1.0f);
    juce::MemoryBlock mb;
    a.getStateInformation(mb);
    PerdeAudioProcessor b;
    b.setStateInformation(mb.getData(), (int)mb.getSize());
    const EngineParams pa = toEngineParams(a.apvts), pb = toEngineParams(b.apvts);
    REQUIRE(pb.notes.key == 5);
    REQUIRE(pb.notes.scale == ScaleType::HarmonicMinor);
    REQUIRE(std::fabs(pb.notes.speedMs - 123.0f) < 0.1f);
    REQUIRE(std::fabs(pb.notes.transitionMs - 77.0f) < 0.1f);
    REQUIRE(std::fabs(pb.notes.humanize - 0.42f) < 0.002f);
    REQUIRE(std::fabs(pb.notes.amount - 0.55f) < 0.002f);
    REQUIRE_FALSE(pb.formantPreserve);
    REQUIRE(pb.voice == VoiceType::LowMale);
    REQUIRE(pb.mode == QualityMode::Tracking);
    REQUIRE(std::fabs(pb.notes.referenceHz - 442.0f) < 0.05f);
    REQUIRE(pb.notes.midiMode == MidiMode::Scale);
    REQUIRE(pb.notes.disabledMask == (1u << 4));
    REQUIRE(pa.notes.disabledMask == pb.notes.disabledMask);
}

TEST_CASE("plugin: defaults are the natural preset", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    const EngineParams e = toEngineParams(p.apvts);
    const EngineParams d = factoryPresets()[0].params;
    REQUIRE(std::fabs(e.notes.speedMs - d.notes.speedMs) < 0.1f);
    REQUIRE(std::fabs(e.notes.transitionMs - d.notes.transitionMs) < 0.1f);
    REQUIRE(std::fabs(e.notes.humanize - d.notes.humanize) < 0.002f);
    REQUIRE(e.voice == VoiceType::Alto);
    REQUIRE(e.mode == QualityMode::Mix);
    REQUIRE(e.formantPreserve);
}

TEST_CASE("plugin: latency is reported to the host", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    p.prepareToPlay(48000, 512);
    REQUIRE(p.getLatencySamples() == Engine::latencyFor(48000, VoiceType::Alto, QualityMode::Mix));
    setParam(p, ids::voice, 3);   // Low Male
    std::vector<float> out;
    processSignal(p, std::vector<float>(4800, 0.0f), out, 512);
    p.updateHostLatency();   // what the 30 Hz message-thread timer does
    REQUIRE(p.getLatencySamples() == Engine::latencyFor(48000, VoiceType::LowMale, QualityMode::Mix));
}

TEST_CASE("plugin: processes arbitrary blocks", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    p.prepareToPlay(44100, 1024);
    const auto x = test::vowel(44100, test::steadyVowel(200.0, 1.0));
    for (int block : {1, 33, 1024}) {
        std::vector<float> out;
        processSignal(p, x, out, block);
        for (float v : out) REQUIRE(std::isfinite(v));
    }
}

TEST_CASE("plugin: programs are the factory presets", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    REQUIRE(p.getNumPrograms() == 4);
    REQUIRE(p.getProgramName(0) == juce::String::fromUTF8("Do\xC4\x9F" "al"));
    REQUIRE(p.getProgramName(3) == "Robot");
    p.setCurrentProgram(3);
    REQUIRE(p.getCurrentProgram() == 3);
    REQUIRE(toEngineParams(p.apvts).notes.speedMs == 0.0f);
    p.setCurrentProgram(1);
    REQUIRE(std::fabs(toEngineParams(p.apvts).notes.amount - 0.70f) < 0.002f);
}

TEST_CASE("plugin: bus layouts", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    juce::AudioProcessor::BusesLayout mono, stereo, surround;
    mono.inputBuses.add(juce::AudioChannelSet::mono()); mono.outputBuses.add(juce::AudioChannelSet::mono());
    stereo.inputBuses.add(juce::AudioChannelSet::stereo()); stereo.outputBuses.add(juce::AudioChannelSet::stereo());
    surround.inputBuses.add(juce::AudioChannelSet::create5point1()); surround.outputBuses.add(juce::AudioChannelSet::create5point1());
    REQUIRE(p.isBusesLayoutSupported(mono));
    REQUIRE(p.isBusesLayoutSupported(stereo));
    REQUIRE_FALSE(p.isBusesLayoutSupported(surround));
}

TEST_CASE("plugin: MIDI target note", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    setParam(p, ids::midiMode, 1);       // Target
    setParam(p, ids::speed, 0.0f); setParam(p, ids::transition, 0.0f); setParam(p, ids::humanize, 0.0f);
    p.prepareToPlay(48000, 512);
    const double f = 440.0 * std::pow(2.0, (64.3 - 69.0) / 12.0);
    const auto x = test::vowel(48000, test::steadyVowel(f, 1.0));
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 67, (juce::uint8)100), 0);
    std::vector<float> out;
    processSignal(p, x, out, 512, &midi);
    const int L = p.getLatencySamples();
    const double got = test::measureF0(out.data() + L + 19200, 19200, 48000, 60, 1200);
    INFO("got " << got);
    REQUIRE(std::fabs(test::cents(got, 392.0)) < 5.0);
}

TEST_CASE("plugin: bypass keeps the latency", "[plugin]") {
    Juce j;
    PerdeAudioProcessor p;
    p.prepareToPlay(48000, 256);
    const auto x = test::vowel(48000, test::steadyVowel(233.0, 0.5));
    std::vector<float> out(x.size());
    juce::AudioBuffer<float> buf(2, 256);
    for (size_t pos = 0; pos + 256 <= x.size(); pos += 256) {
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x.data() + pos, 256);
        juce::MidiBuffer m;
        p.processBlockBypassed(buf, m);
        std::copy(buf.getReadPointer(0), buf.getReadPointer(0) + 256, out.begin() + (long)pos);
    }
    const int L = p.getLatencySamples();
    for (size_t i = 12000; i + L < out.size() - 512; ++i) REQUIRE(std::fabs(out[i + L] - x[i]) < 1e-5f);
}
