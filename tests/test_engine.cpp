#include <catch2/catch_test_macros.hpp>
#include <perde/Engine.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "support/Analysis.h"
#include "support/SignalGen.h"

using namespace perde;
using namespace perde::test;

namespace {
using Stereo = std::vector<std::vector<float>>;

Stereo processAll(Engine& e, const Stereo& in, int block) {
    const int ch = (int)in.size();
    const size_t n = in[0].size();
    Stereo out(ch, std::vector<float>(n));
    for (size_t pos = 0; pos < n; pos += block) {
        const int m = (int)std::min<size_t>(block, n - pos);
        std::vector<const float*> ip(ch); std::vector<float*> op(ch);
        for (int c = 0; c < ch; ++c) { ip[c] = in[c].data() + pos; op[c] = out[c].data() + pos; }
        e.process(ip.data(), op.data(), ch, m);
    }
    return out;
}

Stereo processRandomBlocks(Engine& e, const Stereo& in, uint32_t seed) {
    const int ch = (int)in.size();
    const size_t n = in[0].size();
    Stereo out(ch, std::vector<float>(n));
    Rng rng(seed);
    size_t pos = 0;
    while (pos < n) {
        int m = (int)(rng.uniform() * 4097);
        if (rng.uniform() < 0.1) m = 0;
        m = (int)std::min<size_t>(m, n - pos);
        std::vector<const float*> ip(ch); std::vector<float*> op(ch);
        for (int c = 0; c < ch; ++c) { ip[c] = in[c].data() + pos; op[c] = out[c].data() + pos; }
        e.process(ip.data(), op.data(), ch, m);
        pos += m;
    }
    return out;
}

EngineParams presetParams(const char* name) {
    for (const auto& p : factoryPresets()) if (std::string(p.name) == name) return p.params;
    FAIL("no preset " << name);
    return {};
}

Stereo mono2(const std::vector<float>& x) { return {x, x}; }
} // namespace

TEST_CASE("engine: latency reported equals measured", "[engine]") {
    for (double sr : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0})
        for (VoiceType v : {VoiceType::Soprano, VoiceType::Alto, VoiceType::Tenor, VoiceType::LowMale, VoiceType::Instrument})
            for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
                Engine e; e.prepare(sr, 512, 2);
                EngineParams p; p.voice = v; p.mode = m; p.notes.amount = 0.0f;
                e.setParams(p);
                const int L = e.latencySamples();
                const double tmax = sr / voiceRange(v).minHz;
                const double bound = (m == QualityMode::Tracking ? 1.25 : 3.5) * tmax + 0.002 * sr;
                INFO("sr " << sr << " voice " << int(v) << " mode " << int(m) << " L " << L << " bound " << bound);
                REQUIRE(L == Engine::latencyFor(sr, v, m));
                REQUIRE(L <= bound);
                const auto& r = voiceRange(v);
                const auto x = vowel(sr, steadyVowel(std::sqrt(double(r.minHz) * r.maxHz), 0.6));
                const auto y = processAll(e, mono2(x), 512);
                double maxErr = 0;
                for (size_t i = (size_t)(0.3 * sr); i + L < x.size(); ++i) maxErr = std::max(maxErr, (double)std::fabs(y[0][i + L] - x[i]));
                REQUIRE(maxErr < 1e-5);
            }
}

TEST_CASE("engine: end-to-end correction", "[engine]") {
    const double sr = 48000;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        Engine e; e.prepare(sr, 512, 2);
        EngineParams p = presetParams("Robot"); p.mode = m;
        e.setParams(p);
        const auto x = vowel(sr, steadyVowel(220.0 * std::pow(2.0, 30.0 / 1200.0), 1.0));
        const auto y = processAll(e, mono2(x), 256);
        const int L = e.latencySamples();
        const double f = measureF0(y[0].data() + L + (int)(0.4 * sr), (int)(0.4 * sr), sr, 60, 1200);
        INFO("mode " << int(m) << " got " << f);
        REQUIRE(std::fabs(cents(f, 220.0)) < 5.0);
    }
}

TEST_CASE("engine: block-size invariance", "[engine]") {
    const double sr = 44100;
    VowelSpec s = steadyVowel(196.0, 1.5);
    s.vibratoHz = 5.5; s.vibratoCents = 60; s.jitter = 0.004; s.shimmer = 0.02;
    s.f0Points = {{0.0, 190.0}, {0.7, 200.0}, {0.71, 246.0}, {1.5, 250.0}};
    auto x = vowel(sr, s);
    const auto nz = noise(sr, 0.2, 0.05f, 4, 3000);
    for (size_t i = 0; i < nz.size(); ++i) x[(size_t)(0.4 * sr) + i] = nz[i];     // an unvoiced gap
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        EngineParams p = presetParams("Doğal"); p.mode = m;
        Engine a; a.prepare(sr, 4096, 2); a.setParams(p);
        Engine b; b.prepare(sr, 4096, 2); b.setParams(p);
        const auto ya = processAll(a, mono2(x), 512);
        const auto yb = processRandomBlocks(b, mono2(x), 77);
        double d = 0;
        for (size_t i = 0; i < x.size(); ++i) d = std::max(d, (double)std::fabs(ya[0][i] - yb[0][i]));
        INFO("mode " << int(m) << " max diff " << d);
        REQUIRE(d < 1e-6);
    }
}

TEST_CASE("engine: reset clears state", "[engine]") {
    const double sr = 48000;
    const auto x1 = vowel(sr, steadyVowel(300.0, 0.5));
    const auto x2 = vowel(sr, steadyVowel(180.0, 0.6, 'o'));
    Engine a; a.prepare(sr, 512, 2); a.setParams(presetParams("Pop Sıkı"));
    Engine b; b.prepare(sr, 512, 2); b.setParams(presetParams("Pop Sıkı"));
    processAll(a, mono2(x1), 300);
    a.reset();
    const auto ya = processAll(a, mono2(x2), 512);
    const auto yb = processAll(b, mono2(x2), 512);
    for (size_t i = 0; i < x2.size(); ++i) REQUIRE(ya[0][i] == yb[0][i]);
}

TEST_CASE("engine: silence, DC, full-scale noise", "[engine]") {
    const double sr = 48000;
    Engine e; e.prepare(sr, 512, 2); e.setParams(presetParams("Robot"));
    const auto ys = processAll(e, mono2(std::vector<float>(48000, 0.0f)), 512);
    for (float v : ys[0]) REQUIRE(v == 0.0f);
    const auto yd = processAll(e, mono2(std::vector<float>(48000, 0.5f)), 512);
    for (float v : yd[0]) { REQUIRE(std::isfinite(v)); REQUIRE(std::fabs(v) <= 4.0f); }
    auto n = noise(sr, 1.0, 1.0f, 8);
    const auto yn = processAll(e, mono2(n), 512);
    for (float v : yn[0]) { REQUIRE(std::isfinite(v)); REQUIRE(std::fabs(v) <= 4.0f); }
    std::vector<float> bad(4800, 0.1f); bad[100] = NAN; bad[200] = INFINITY;
    const auto yb = processAll(e, mono2(bad), 512);
    for (float v : yb[0]) REQUIRE(std::isfinite(v));
}

TEST_CASE("engine: quiet and clipped inputs", "[engine]") {
    const double sr = 48000;
    const double f0 = 220.0 * std::pow(2.0, 30.0 / 1200.0);
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        {   // whisper-level take, peak -45 dBFS
            VowelSpec s = steadyVowel(f0, 1.0); s.amp = (float)std::pow(10.0, -45.0 / 20.0);
            const auto x = vowel(sr, s);
            Engine e; e.prepare(sr, 512, 2); EngineParams p = presetParams("Robot"); p.mode = m; e.setParams(p);
            const auto y = processAll(e, mono2(x), 512);
            const int L = e.latencySamples();
            const double f = measureF0(y[0].data() + L + (int)(0.4 * sr), (int)(0.4 * sr), sr, 60, 1200);
            const double dl = rmsDb(y[0].data() + L + (int)(0.3 * sr), (int)(0.5 * sr)) - rmsDb(x.data() + (int)(0.3 * sr), (int)(0.5 * sr));
            INFO("quiet mode " << int(m) << " f " << f << " level " << dl);
            REQUIRE(std::fabs(cents(f, 220.0)) < 5.0);
            REQUIRE(std::fabs(dl) < 0.5);
        }
        {   // hot take, hard-clipped
            auto x = vowel(sr, steadyVowel(f0, 1.0));
            for (float& v : x) v = std::clamp(v * 10.0f, -0.3f, 0.3f);
            Engine e; e.prepare(sr, 512, 2); EngineParams p = presetParams("Robot"); p.mode = m; e.setParams(p);
            const auto y = processAll(e, mono2(x), 512);
            const int L = e.latencySamples();
            for (float v : y[0]) REQUIRE(std::isfinite(v));
            const double dl = rmsDb(y[0].data() + L + (int)(0.3 * sr), (int)(0.5 * sr)) - rmsDb(x.data() + (int)(0.3 * sr), (int)(0.5 * sr));
            INFO("clipped mode " << int(m) << " level " << dl);
            REQUIRE(std::fabs(dl) < 1.0);
            for (int w = 0; w < 6; ++w) {   // no octave jump anywhere in the steady part
                const double f = measureF0(y[0].data() + L + (int)((0.2 + 0.1 * w) * sr), (int)(0.1 * sr), sr, 60, 1200);
                INFO("window " << w << " f " << f);
                REQUIRE(std::fabs(cents(f, 220.0)) < 100.0);
            }
        }
    }
}

TEST_CASE("engine: parameter automation sweep", "[engine]") {
    const double sr = 48000;
    VowelSpec s = steadyVowel(233.0, 5.0);
    s.vibratoHz = 5; s.vibratoCents = 40;
    const auto x = vowel(sr, s);
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        Engine e; e.prepare(sr, 480, 2);
        EngineParams p = presetParams("Doğal"); p.mode = m;
        Rng rng(5);
        Stereo out(2, std::vector<float>(x.size()));
        for (size_t pos = 0; pos < x.size(); pos += 480) {
            p.notes.key = (int)(rng.uniform() * 12);
            p.notes.scale = (ScaleType)(int)(rng.uniform() * (int)ScaleType::Count);
            p.notes.speedMs = (float)(rng.uniform() * 400);
            p.notes.amount = (float)rng.uniform();
            e.setParams(p);
            const float* ip[2] = {x.data() + pos, x.data() + pos};
            float* op[2] = {out[0].data() + pos, out[1].data() + pos};
            e.process(ip, op, 2, (int)std::min<size_t>(480, x.size() - pos));
        }
        for (float v : out[0]) REQUIRE(std::isfinite(v));
        const int c = countClicks(out[0].data() + (int)(0.2 * sr), (int)(4.5 * sr), sr);
        INFO("mode " << int(m) << " clicks " << c);
        REQUIRE(c == 0);
    }
}

TEST_CASE("engine: stereo shares analysis", "[engine]") {
    const double sr = 48000;
    VowelSpec s = steadyVowel(210.0, 0.8); s.vibratoHz = 5; s.vibratoCents = 30;
    const auto x = vowel(sr, s);
    std::vector<float> half(x); for (float& v : half) v *= 0.5f;
    Engine e; e.prepare(sr, 512, 2); e.setParams(presetParams("Pop Sıkı"));
    const auto y = processAll(e, {x, x}, 512);
    for (size_t i = 0; i < x.size(); ++i) REQUIRE(y[0][i] == y[1][i]);
    Engine f; f.prepare(sr, 512, 2); f.setParams(presetParams("Pop Sıkı"));
    const auto z = processAll(f, {half, x}, 512);
    for (size_t i = 0; i < x.size(); ++i) REQUIRE(std::fabs(z[0][i] - 0.5f * z[1][i]) < 1e-6f);
}

TEST_CASE("engine: telemetry flows", "[engine]") {
    const double sr = 48000;
    Engine e; e.prepare(sr, 512, 2); e.setParams(presetParams("Doğal"));
    const auto x = vowel(sr, steadyVowel(220.0, 0.5));
    processAll(e, mono2(x), 512);
    Telemetry t; int n = 0, voiced = 0;
    while (e.popTelemetry(t)) { ++n; voiced += t.voiced ? 1 : 0; }
    REQUIRE(n >= 0.5 * 1000 / 2);
    REQUIRE(voiced > n / 2);
    // never popped for 20 s: process keeps running, the FIFO just drops
    const auto long_x = vowel(sr, steadyVowel(220.0, 20.0));
    processAll(e, mono2(long_x), 4096);
    n = 0; while (e.popTelemetry(t)) ++n;
    REQUIRE(n <= 2048);
}

TEST_CASE("engine: presets exist", "[engine]") {
    const auto& ps = factoryPresets();
    REQUIRE(ps.size() == 4);
    REQUIRE(std::string(ps[0].name) == "Doğal");
    REQUIRE(std::string(ps[1].name) == "Hafif Dokunuş");
    REQUIRE(std::string(ps[2].name) == "Pop Sıkı");
    REQUIRE(std::string(ps[3].name) == "Robot");
    REQUIRE(ps[3].params.notes.speedMs == 0.0f);
}

TEST_CASE("engine: voice and mode changes update latency", "[engine]") {
    const double sr = 48000;
    Engine e; e.prepare(sr, 512, 2);
    EngineParams p; p.voice = VoiceType::Soprano; p.mode = QualityMode::Tracking; e.setParams(p);
    const int a = e.latencySamples();
    p.voice = VoiceType::LowMale; e.setParams(p);
    const int b = e.latencySamples();
    p.mode = QualityMode::Mix; e.setParams(p);
    const int c = e.latencySamples();
    REQUIRE(a < b);
    REQUIRE(b < c);
    const auto x = vowel(sr, steadyVowel(100.0, 0.5));
    const auto y = processAll(e, mono2(x), 512);
    for (float v : y[0]) REQUIRE(std::isfinite(v));
}

TEST_CASE("engine: octave changes on a held pitch class never swing the output", "[engine]") {
    // Hard tune with a 40 ms transition (the KURULUM Robot tip), on (1) a breathy held note whose
    // detection is octave-ambiguous and (2) a sung octave leap on the same pitch class. The output
    // must sit on the target note in every 20 ms window after onset, never an octave or a glide away.
    const double sr = 48000;
    struct C { double f0; char vw; VoiceType v; double leapAt; };
    for (const C c : {C{182.0, 'a', VoiceType::Alto, 0}, C{185.0, 'a', VoiceType::Tenor, 0}, C{264.0, 'e', VoiceType::Soprano, 0},
                      C{222.0, 'o', VoiceType::Alto, 0.75}})
        for (QualityMode m : {QualityMode::Mix, QualityMode::Tracking}) {
            VowelSpec s;
            s.seconds = 1.5; s.vowel = c.vw; s.seed = 7;
            s.jitter = c.leapAt > 0 ? 0.005 : 0.02; s.shimmer = c.leapAt > 0 ? 0.03 : 0.15; s.snrDb = c.leapAt > 0 ? 30 : 15;
            s.f0Points = {{0.0, c.f0}};
            if (c.leapAt > 0) s.f0Points = {{0.0, c.f0}, {c.leapAt, c.f0}, {c.leapAt + 0.0001, 2 * c.f0}};
            const auto x = vowel(sr, s);
            Engine e; e.prepare(sr, 512, 2);
            EngineParams p = presetParams("Robot");
            p.notes.transitionMs = 40.0f;
            p.notes.scale = ScaleType::Chromatic;
            p.voice = c.v; p.mode = m;
            e.setParams(p);
            // Commanded correction from telemetry: output - target must stay on the note. The audio
            // check runs on the clean leap only: on the breathy H2-dominant vowels the measuring tool
            // itself is octave-ambiguous (it misreads the untouched input in a third of the windows).
            Stereo y(2, std::vector<float>(x.size()));
            int teleBad = 0, tele = 0;
            for (size_t pos = 0; pos < x.size(); pos += 512) {
                const int k = (int)std::min<size_t>(512, x.size() - pos);
                const float* ip[2] = {x.data() + pos, x.data() + pos};
                float* op[2] = {y[0].data() + pos, y[1].data() + pos};
                e.process(ip, op, 2, k);
                Telemetry t;
                while (e.popTelemetry(t)) {
                    if (!t.voiced || pos < static_cast<size_t>(0.25 * sr)) continue;
                    ++tele;
                    if (std::fabs(t.outputMidi - t.targetMidi) > 0.5f) ++teleBad;
                }
            }
            const int L = e.latencySamples();
            const int win = static_cast<int>(0.02 * sr);
            int bad = 0, n = 0;
            for (double t = 0.25; t + 0.02 < s.seconds - 0.05; t += 0.02) {
                if (c.leapAt > 0 && std::fabs(t - c.leapAt) < 0.08) continue;   // the leap itself
                const double fin = trueF0At(s, t + 0.01);
                const double fmeas = measureF0(x.data() + static_cast<int>(t * sr), win, sr, 60, 1200);
                if (!(fmeas > 0) || std::fabs(cents(fmeas, fin)) > 50.0) continue;
                const double target = 440.0 * std::pow(2.0, std::round(12.0 * std::log2(fin / 440.0)) / 12.0);
                const double fo = measureF0(y[0].data() + L + static_cast<int>(t * sr), win, sr, 60, 1200);
                ++n;
                if (!(fo > 0) || std::fabs(cents(fo, target)) > 50.0) ++bad;
            }
            INFO("f0 " << c.f0 << " vowel " << c.vw << " voice " << (int)c.v << " mode " << (int)m << " windows off target " << bad << "/" << n
                       << " telemetry off target " << teleBad << "/" << tele);
            REQUIRE(tele > 0);
            REQUIRE(double(teleBad) / tele < 0.02);
            if (c.leapAt > 0) {
                REQUIRE(n >= 20);
                REQUIRE(bad <= n / 20);
            }
        }
}
