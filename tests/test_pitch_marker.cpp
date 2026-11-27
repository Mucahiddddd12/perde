#include <catch2/catch_test_macros.hpp>
#include <perde/PitchMarker.h>

#include <cmath>
#include <vector>

#include "support/Analysis.h"
#include "support/SignalGen.h"

using namespace perde;
using namespace perde::test;

namespace {
struct Run { std::vector<Mark> marks; bool lookaheadViolated = false; };

// Feeds audio + an exact pitch track (from the VowelSpec, or unvoiced) in blocks.
Run runMarker(double sr, QualityMode m, const std::vector<float>& x, const VowelSpec* spec, int block = 256) {
    AudioRing ring; ring.prepare(1 << 16);
    PitchTrack track; track.prepare(4096, sr);
    PitchMarker pm; pm.prepare(sr, voiceRange(VoiceType::Tenor), m);
    Run r;
    const int hop = 72;
    int64_t nextEst = 0;
    size_t pos = 0;
    // Updates happen at hop boundaries (as in the Engine), whatever the block size.
    while (pos < x.size()) {
        const size_t blockEnd = std::min(x.size(), pos + (size_t)block);
        while (pos < blockEnd) {
            const int64_t toBoundary = hop - (ring.end() % hop);
            const int n = (int)std::min<int64_t>(toBoundary, (int64_t)(blockEnd - pos));
            ring.push(x.data() + pos, n);
            pos += n;
            if (ring.end() % hop != 0) continue;
            while (nextEst + 600 <= ring.end()) {   // estimates lag the newest sample by ~600
                PitchEstimate e; e.center = nextEst;
                if (spec) { e.hz = (float)trueF0At(*spec, nextEst / sr); e.voiced = true; e.confidence = 1; }
                track.push(e);
                nextEst += hop;
            }
            pm.update(ring, track);
            for (int i = 0; i < pm.count(); ++i) {
                const Mark& mk = pm.mark(i);
                if (mk.voiced && mk.pos + pm.lookaheadPeriods() * mk.period > ring.end() + 1) r.lookaheadViolated = true;
            }
            int first = pm.count();
            for (int i = pm.count() - 1; i >= 0; --i) {
                if (!r.marks.empty() && pm.mark(i).pos <= r.marks.back().pos) break;
                first = i;
            }
            for (int i = first; i < pm.count(); ++i) r.marks.push_back(pm.mark(i));
        }
    }
    return r;
}

double ncc(const std::vector<float>& x, int64_t endA, int64_t endB, int len) {
    double ab = 0, aa = 0, bb = 0;
    for (int k = 1; k <= len; ++k) {
        const double a = x[(size_t)(endA - k)], b = x[(size_t)(endB - k)];
        ab += a * b; aa += a * a; bb += b * b;
    }
    return ab / std::sqrt(std::max(1e-30, aa * bb));
}
} // namespace

TEST_CASE("marker: spacing follows the period", "[marker]") {
    const double sr = 48000;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix})
        for (double f : {110.0, 220.0, 440.0}) {
            const VowelSpec s = steadyVowel(f, 1.0);
            const auto x = vowel(sr, s);
            const auto r = runMarker(sr, m, x, &s);
            int checked = 0;
            for (size_t i = 1; i < r.marks.size(); ++i) {
                if (r.marks[i].pos < sr * 0.1 || !r.marks[i].voiced || !r.marks[i - 1].voiced) continue;
                const double d = double(r.marks[i].pos - r.marks[i - 1].pos), T = sr / f;
                INFO("mode " << int(m) << " f " << f << " delta " << d << " T " << T);
                REQUIRE(std::fabs(d - T) / T < 0.01);
                ++checked;
            }
            REQUIRE(checked > f * 0.8);
        }
}

TEST_CASE("marker: consecutive periods are aligned", "[marker]") {
    const double sr = 48000;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix})
        for (double f : {110.0, 220.0, 440.0}) {
            VowelSpec s = steadyVowel(f, 1.0);
            s.jitter = 0.005; s.shimmer = 0.02;
            const auto x = vowel(sr, s);
            const auto r = runMarker(sr, m, x, &s);
            for (size_t i = 1; i < r.marks.size(); ++i) {
                if (r.marks[i].pos < sr * 0.1 || !r.marks[i].voiced || !r.marks[i - 1].voiced) continue;
                const int T = (int)std::lround(sr / f);
                const double c = ncc(x, r.marks[i].pos, r.marks[i - 1].pos, T);
                INFO("mode " << int(m) << " f " << f << " ncc " << c);
                REQUIRE(c >= 0.95);
            }
        }
}

TEST_CASE("marker: tracking marks respect the available audio", "[marker]") {
    const double sr = 48000;
    const VowelSpec s = steadyVowel(150.0, 0.5);
    const auto x = vowel(sr, s);
    for (int block : {1, 32, 333}) {
        const auto r = runMarker(sr, QualityMode::Tracking, x, &s, block);
        REQUIRE_FALSE(r.lookaheadViolated);
        REQUIRE(r.marks.size() > 50);
    }
}

TEST_CASE("marker: unvoiced pseudo marks every 5 ms", "[marker]") {
    const double sr = 48000;
    const auto x = noise(sr, 0.5, 0.1f, 9);
    const auto r = runMarker(sr, QualityMode::Mix, x, nullptr);
    REQUIRE(r.marks.size() > 80);
    for (size_t i = 1; i < r.marks.size(); ++i) {
        REQUIRE_FALSE(r.marks[i].voiced);
        REQUIRE(std::llabs(r.marks[i].pos - r.marks[i - 1].pos - 240) <= 1);
    }
}

TEST_CASE("marker: block size does not change marks", "[marker]") {
    const double sr = 44100;
    VowelSpec s = steadyVowel(180.0, 0.6);
    s.vibratoHz = 5; s.vibratoCents = 40;
    const auto x = vowel(sr, s);
    const auto ref = runMarker(sr, QualityMode::Mix, x, &s, 4096);
    for (int block : {1, 13, 500}) {
        const auto r = runMarker(sr, QualityMode::Mix, x, &s, block);
        REQUIRE(r.marks.size() == ref.marks.size());
        for (size_t i = 0; i < r.marks.size(); ++i) REQUIRE(r.marks[i].pos == ref.marks[i].pos);
    }
}
