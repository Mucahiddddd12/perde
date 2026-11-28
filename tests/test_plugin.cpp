#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <thread>
#include <vector>

#include "PluginProcessor.h"
#include "Parameters.h"
#include "support/AllocTrap.h"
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

TEST_CASE("plugin: the audio thread never allocates", "[plugin]") {
    // processBlock with MIDI, automation between blocks, structural changes (voice, mode) and bypass.
    Juce j;
    PerdeAudioProcessor p;
    p.prepareToPlay(48000.0, 512);
    const auto x = test::vowel(48000.0, test::steadyVowel(220.0, 2.0));
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    midi.ensureSize(64);
    auto block = [&](size_t pos, bool bypass) {
        for (int c = 0; c < 2; ++c) buf.copyFrom(c, 0, x.data() + pos, 512);
        if (bypass) p.processBlockBypassed(buf, midi); else p.processBlock(buf, midi);
    };
    for (size_t pos = 0; pos + 512 <= 24000; pos += 512) block(pos, false);   // warm up
    long worst = 0;
    int i = 0;
    for (size_t pos = 24000; pos + 512 <= x.size(); pos += 512, ++i) {
        setParam(p, ids::speed, static_cast<float>(i % 200));
        setParam(p, ids::disable(i % 12), static_cast<float>(i % 2));
        if (i % 40 == 10) setParam(p, ids::voice, static_cast<float>((i / 40) % 5));
        if (i % 40 == 30) setParam(p, ids::mode, static_cast<float>((i / 40) % 2));
        midi.clear();
        if (i % 16 == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 57, (juce::uint8)100), 0);
        if (i % 16 == 8) midi.addEvent(juce::MidiMessage::noteOff(1, 57), 0);
        test::armAllocTrap(true);
        block(pos, i % 25 == 0);
        test::armAllocTrap(false);
        worst = std::max(worst, test::allocationsWhileArmed());
    }
    INFO("allocations in the worst block: " << worst);
    REQUIRE(worst == 0);
}

TEST_CASE("plugin: host automation with the editor open does not allocate", "[plugin]") {
    // Hosts may set parameters from the audio thread; nothing listening may allocate there.
    Juce j;
    PerdeAudioProcessor p;
    p.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    REQUIRE(ed != nullptr);
    auto* key = p.apvts.getParameter(ids::key);
    auto* scale = p.apvts.getParameter(ids::scale);
    auto* off = p.apvts.getParameter(ids::disable(4));
    long worst = 0;
    std::thread audio([&] {   // not the message thread, as in a host
        for (int i = 1; i <= 20; ++i) {
            const float k = key->convertTo0to1(static_cast<float>(i % 12)), sc = scale->convertTo0to1(static_cast<float>(i % 5));
            test::armAllocTrap(true);
            key->setValueNotifyingHost(k);
            scale->setValueNotifyingHost(sc);
            off->setValueNotifyingHost(static_cast<float>(i % 2));
            test::armAllocTrap(false);
            worst = std::max(worst, test::allocationsWhileArmed());
        }
    });
    audio.join();
    INFO("allocations per automation burst: " << worst);
    REQUIRE(worst == 0);
    ed.reset();
}

TEST_CASE("plugin: tail covers the latency so smart-disable keeps the last note", "[plugin]") {
    // Hosts that sleep silent plugins (FL Studio smart disable) wait for the tail; the corrected
    // audio comes out latency samples after the input stops.
    Juce j;
    PerdeAudioProcessor p;
    for (const int mode : {0, 1})
        for (const int voice : {0, 3, 4}) {
            setParam(p, ids::mode, static_cast<float>(mode));
            setParam(p, ids::voice, static_cast<float>(voice));
            p.prepareToPlay(44100.0, 512);
            std::vector<float> out;
            processSignal(p, std::vector<float>(4096, 0.0f), out, 512);   // engine picks up the parameters
            const double need = static_cast<double>(p.engineLatency()) / 44100.0;
            INFO("mode " << mode << " voice " << voice << " latency " << need << " s, tail " << p.getTailLengthSeconds() << " s");
            REQUIRE(p.getTailLengthSeconds() >= need + 0.01);
        }
}
