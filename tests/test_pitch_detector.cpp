#include <catch2/catch_test_macros.hpp>
#include <perde/PitchDetector.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "support/Analysis.h"
#include "support/SignalGen.h"

using namespace perde;
using namespace perde::test;

namespace {
std::vector<PitchEstimate> runDetector(double sr, VoiceType v, QualityMode m, const std::vector<float>& x, int block = 256) {
    PitchDetector d;
    d.prepare(sr, voiceRange(v), m);
    std::vector<PitchEstimate> all, tmp(4096);
    for (size_t pos = 0; pos < x.size(); pos += block) {
        const int n = (int)std::min<size_t>(block, x.size() - pos);
        const int k = d.process(x.data() + pos, n, tmp.data(), (int)tmp.size());
        all.insert(all.end(), tmp.begin(), tmp.begin() + k);
    }
    return all;
}

struct Stats { double medianAbsCents = 0, octaveErrorRate = 0, voicedFraction = 0; int frames = 0; };

Stats score(const std::vector<PitchEstimate>& est, double sr, const VowelSpec& spec, double skipSec = 0.1) {
    std::vector<double> errs;
    int frames = 0, voicedFrames = 0, octave = 0;
    for (const auto& e : est) {
        const double t = e.center / sr;
        if (t < skipSec || t > spec.seconds - 0.05) continue;
        ++frames;
        REQUIRE(std::isfinite(e.hz));
        if (!e.voiced) continue;
        ++voicedFrames;
        const double c = cents(e.hz, trueF0At(spec, t));
        errs.push_back(std::fabs(c));
        if (std::fabs(std::fabs(c) - 1200.0) < 300.0 || std::fabs(c) > 900.0) ++octave;
    }
    Stats s;
    s.frames = frames;
    s.voicedFraction = frames ? double(voicedFrames) / frames : 0;
    s.octaveErrorRate = voicedFrames ? double(octave) / voicedFrames : 1;
    if (!errs.empty()) {
        std::nth_element(errs.begin(), errs.begin() + errs.size() / 2, errs.end());
        s.medianAbsCents = errs[errs.size() / 2];
    } else s.medianAbsCents = 1e9;
    return s;
}
} // namespace

TEST_CASE("detector: vowels across voice ranges", "[detector]") {
    for (double sr : {44100.0, 48000.0})
        for (VoiceType v : {VoiceType::Soprano, VoiceType::Alto, VoiceType::Tenor, VoiceType::LowMale, VoiceType::Instrument})
            for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
                const auto r = voiceRange(v);
                for (double f : {1.1 * r.minHz, std::sqrt(double(r.minHz) * r.maxHz), 0.9 * r.maxHz}) {
                    VowelSpec s = steadyVowel(f, 1.0);
                    s.jitter = 0.005; s.shimmer = 0.03; s.snrDb = 20; s.seed = 11;
                    const auto st = score(runDetector(sr, v, m, vowel(sr, s)), sr, s);
                    INFO("sr " << sr << " voice " << int(v) << " mode " << int(m) << " f0 " << f
                         << " median " << st.medianAbsCents << " oct " << st.octaveErrorRate << " voiced " << st.voicedFraction);
                    CHECK(st.medianAbsCents <= 5.0);
                    CHECK(st.octaveErrorRate < 0.005);
                    CHECK(st.voicedFraction >= 0.95);
                }
            }
}

TEST_CASE("detector: vibrato tracked", "[detector]") {
    const double sr = 48000;
    VowelSpec s = steadyVowel(220.0, 1.5);
    s.vibratoHz = 5.5; s.vibratoCents = 50;
    const auto st = score(runDetector(sr, VoiceType::Alto, QualityMode::Mix, vowel(sr, s)), sr, s);
    INFO("median " << st.medianAbsCents);
    REQUIRE(st.medianAbsCents < 10.0);
    REQUIRE(st.voicedFraction >= 0.95);
}

TEST_CASE("detector: noise is unvoiced", "[detector]") {
    const double sr = 48000;
    for (double hp : {0.0, 3000.0}) {
        const auto x = noise(sr, 1.0, 0.1f, 5, hp);
        const auto est = runDetector(sr, VoiceType::Alto, QualityMode::Mix, x);
        int unv = 0, n = 0;
        for (const auto& e : est) if (e.center > sr * 0.05) { ++n; unv += e.voiced ? 0 : 1; }
        INFO("hp " << hp << " unvoiced " << double(unv) / n);
        REQUIRE(double(unv) / n >= 0.95);
    }
}

TEST_CASE("detector: silence", "[detector]") {
    const std::vector<float> x(48000, 0.0f);
    for (const auto& e : runDetector(48000, VoiceType::Tenor, QualityMode::Tracking, x)) {
        REQUIRE_FALSE(e.voiced);
        REQUIRE(std::isfinite(e.hz));
        REQUIRE(std::isfinite(e.confidence));
    }
}

TEST_CASE("detector: below-range input never yields octave-up voiced pitch", "[detector]") {
    const double sr = 48000;
    for (char vw : {'a', 'e', 'i', 'o', 'u'}) {
        VowelSpec s = steadyVowel(90.0, 1.0, vw);
        s.jitter = 0.005; s.shimmer = 0.03; s.snrDb = 30;
        const auto est = runDetector(sr, VoiceType::Alto, QualityMode::Mix, vowel(sr, s));
        int bad = 0, n = 0;
        for (const auto& e : est) {
            if (e.center < sr * 0.1) continue;
            ++n;
            if (e.voiced && std::fabs(cents(e.hz, 180.0)) < 50.0) ++bad;
        }
        INFO("vowel " << vw << " octave-up frames " << bad << "/" << n);
        REQUIRE(double(bad) / n < 0.005);
    }
}

TEST_CASE("detector: sung octave leap accepted", "[detector]") {
    const double sr = 48000;
    VowelSpec s;
    s.f0Points = {{0.0, 220.0}, {0.5, 220.0}, {0.5001, 440.0}};
    s.seconds = 1.0;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        const auto est = runDetector(sr, VoiceType::Alto, m, vowel(sr, s));
        for (const auto& e : est) {
            if (e.center < 0.56 * sr || e.center > 0.95 * sr) continue;
            INFO("t " << e.center / sr << " hz " << e.hz);
            REQUIRE(e.voiced);
            REQUIRE(std::fabs(cents(e.hz, 440.0)) < 10.0);
        }
    }
}

TEST_CASE("detector: lead vocal tracked under 20 dB bleed", "[detector]") {
    const double sr = 48000;
    VowelSpec lead = steadyVowel(196.0, 1.0, 'a');
    lead.jitter = 0.003; lead.shimmer = 0.02;
    VowelSpec bleed = steadyVowel(261.6, 1.0, 'o');
    bleed.amp = 0.05f; bleed.seed = 3;
    auto x = vowel(sr, lead);
    const auto b = vowel(sr, bleed);
    for (size_t i = 0; i < x.size(); ++i) x[i] += b[i];
    const auto st = score(runDetector(sr, VoiceType::Alto, QualityMode::Mix, x), sr, lead);
    INFO("median " << st.medianAbsCents << " voiced " << st.voicedFraction);
    REQUIRE(st.medianAbsCents < 5.0);
    REQUIRE(st.voicedFraction >= 0.9);
}

TEST_CASE("detector: block size does not change estimates", "[detector]") {
    const double sr = 44100;
    VowelSpec s = steadyVowel(150.0, 0.6);
    s.vibratoHz = 5; s.vibratoCents = 30;
    const auto x = vowel(sr, s);
    const auto ref = runDetector(sr, VoiceType::Tenor, QualityMode::Tracking, x, 4096);
    for (int block : {1, 7, 64}) {
        const auto e = runDetector(sr, VoiceType::Tenor, QualityMode::Tracking, x, block);
        REQUIRE(e.size() == ref.size());
        for (size_t i = 0; i < e.size(); ++i) {
            REQUIRE(e[i].center == ref[i].center);
            REQUIRE(e[i].hz == ref[i].hz);
            REQUIRE(e[i].voiced == ref[i].voiced);
        }
    }
}

TEST_CASE("detector: irregular, breathy voices keep their octave", "[detector]") {
    // Found on a real breathy pop vocal: the detector settled an octave low for 0.4 s.
    const double sr = 48000;
    struct C { double f, jit, shim, snr; };
    for (const C c : {C{330, 0.02, 0.2, 15}, C{330, 0.03, 0.1, 15}, C{230, 0.03, 0.2, 10}, C{150, 0.03, 0.2, 10}}) {
        VowelSpec s = steadyVowel(c.f, 1.0);
        s.jitter = c.jit; s.shimmer = c.shim; s.snrDb = c.snr; s.seed = 21;
        const auto st = score(runDetector(sr, VoiceType::Tenor, QualityMode::Mix, vowel(sr, s)), sr, s);
        INFO("f " << c.f << " jitter " << c.jit << " shimmer " << c.shim << " snr " << c.snr << " octave errors " << st.octaveErrorRate);
        REQUIRE(st.octaveErrorRate < 0.01);
    }
}

TEST_CASE("detector: breathy voices keep their octave across every voice range", "[detector]") {
    // Both directions, the whole range of each voice, five vowels. "Realistic" is a breathy singer
    // (1% jitter, 10% shimmer, 20 dB SNR: the spec's 7.1 condition); "harsh" is pathological
    // (2%, 15%, 15 dB) and gets a looser bound.
    const double sr = 48000;
    struct Q { double jit, shim, snr, maxRate; const char* name; };
    for (const Q q : {Q{0.01, 0.10, 20, 0.005, "realistic"}, Q{0.02, 0.15, 15, 0.015, "harsh"}}) {
        for (int vi = 0; vi < 5; ++vi) {
            const VoiceType v = static_cast<VoiceType>(vi);
            const auto r = voiceRange(v);
            long up = 0, down = 0, voicedFrames = 0;
            for (double f = r.minHz * 1.02; f < r.maxHz * 0.95; f *= 1.06)
                for (char vw : {'a', 'e', 'i', 'o', 'u'}) {
                    VowelSpec s = steadyVowel(f, 0.6, vw);
                    s.jitter = q.jit; s.shimmer = q.shim; s.snrDb = q.snr; s.seed = 9; s.formantTuning = true;
                    for (const auto& e : runDetector(sr, v, QualityMode::Mix, vowel(sr, s))) {
                        if (e.center < 0.1 * sr || !e.voiced) continue;
                        ++voicedFrames;
                        const double c = cents(e.hz, f);
                        if (c > 900) ++up; else if (c < -900) ++down;
                    }
                }
            INFO(q.name << " voice " << vi << " octave-up " << up << " octave-down " << down << " of " << voicedFrames);
            REQUIRE(voicedFrames > 0);
            CHECK(double(up) / voicedFrames < q.maxRate);
            CHECK(double(down) / voicedFrames < q.maxRate);
        }
    }
}

TEST_CASE("detector: a note just below the range is never reported an octave up", "[detector]") {
    // A singer gliding just under the voice's lowest note (0.95-0.99 x min), at both host rates.
    for (const double sr : {44100.0, 48000.0})
        for (int vi = 0; vi < 5; ++vi) {
            const VoiceType v = static_cast<VoiceType>(vi);
            const auto r = voiceRange(v);
            for (double fr : {0.95, 0.97, 0.99})
                for (char vw : {'a', 'e', 'i', 'o', 'u'}) {
                    const double f = r.minHz * fr;
                    VowelSpec s = steadyVowel(f, 0.5, vw);
                    s.jitter = 0.005; s.shimmer = 0.03; s.snrDb = 30; s.seed = 3;
                    int bad = 0, n = 0;
                    for (const auto& e : runDetector(sr, v, QualityMode::Mix, vowel(sr, s))) {
                        if (e.center < 0.1 * sr) continue;
                        ++n;
                        if (e.voiced && cents(e.hz, f) > 900) ++bad;
                    }
                    INFO("sr " << sr << " voice " << vi << " f " << f << " vowel " << vw << " octave-up " << bad << "/" << n);
                    REQUIRE(double(bad) / n < 0.005);
                }
        }
}
