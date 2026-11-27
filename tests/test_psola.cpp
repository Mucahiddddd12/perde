#include <catch2/catch_test_macros.hpp>
#include <perde/PsolaShifter.h>

#include <cmath>
#include <functional>
#include <vector>

#include "support/Analysis.h"
#include "support/SignalGen.h"

using namespace perde;
using namespace perde::test;

namespace {
struct RatioCtx { std::function<float(double)> fn; double sr; };
float ratioThunk(const void* c, int64_t pos, int64_t) {
    const auto* r = static_cast<const RatioCtx*>(c);
    return r->fn(pos / r->sr);
}

// Mini engine: exact pitch track, hop-aligned marker updates, shifter rendering in `block`-sized calls.
// Returns output with the latency removed (out[i] corresponds to input i).
std::vector<float> shift(double sr, const std::vector<float>& x, const VowelSpec& spec, QualityMode m, bool formant,
                         std::function<float(double)> ratio, int block = 256) {
    const VoiceRange vr = voiceRange(VoiceType::Tenor);
    const float maxPer = float(sr / vr.minHz);
    const int hop = 72;
    AudioRing ring; ring.prepare(1 << 17);
    PitchTrack track; track.prepare(8192, sr);
    PitchMarker pm; pm.prepare(sr, vr, m);
    PsolaShifter ps; ps.prepare(sr, maxPer, 1, hop);
    ps.setMode(m); ps.setFormantPreserve(formant);
    const int L = PsolaShifter::requiredLatency(m, maxPer, hop);
    ps.reset(0, L);
    RatioCtx ctx{std::move(ratio), sr};
    std::vector<float> padded(x);
    padded.resize(x.size() + L + 4096, 0.0f);
    std::vector<float> out(padded.size());
    int64_t nextEst = 0;
    const int64_t lag = (int64_t)maxPer + 100;
    size_t pos = 0;
    while (pos < padded.size()) {
        const size_t blockEnd = std::min(padded.size(), pos + (size_t)block);
        while (pos < blockEnd) {
            const int64_t toB = hop - (ring.end() % hop);
            const int n = (int)std::min<int64_t>(toB, (int64_t)(blockEnd - pos));
            ring.push(padded.data() + pos, n);
            if (ring.end() % hop == 0) {
                while (nextEst + lag <= ring.end()) {
                    PitchEstimate e; e.center = nextEst;
                    if ((size_t)nextEst < x.size()) { e.hz = (float)trueF0At(spec, nextEst / sr); e.voiced = true; e.confidence = 1; }
                    track.push(e);
                    nextEst += hop;
                }
                pm.update(ring, track);
            }
            float* o = out.data() + pos;
            const AudioRing* rings[1] = {&ring};
            ps.render(rings, 1, pm, ratioThunk, &ctx, &o, n);
            pos += n;
        }
    }
    std::vector<float> aligned(x.size());
    for (size_t i = 0; i < x.size(); ++i) aligned[i] = out[i + L];
    return aligned;
}

double steadyF0(const std::vector<float>& y, double sr, double from, double len) {
    return measureF0(y.data() + (size_t)(from * sr), (int)(len * sr), sr, 60, 1200);
}
} // namespace

TEST_CASE("psola: ratio 1 reproduces the delayed input", "[psola]") {
    const double sr = 48000;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix})
        for (double f : {110.0, 220.0, 440.0}) {
            const VowelSpec s = steadyVowel(f, 0.8);
            const auto x = vowel(sr, s);
            const auto y = shift(sr, x, s, m, true, [](double) { return 1.0f; });
            double e = 0, ref = 0;
            for (size_t i = (size_t)(0.2 * sr); i < (size_t)(0.7 * sr); ++i) { const double d = y[i] - x[i]; e += d * d; ref += double(x[i]) * x[i]; }
            INFO("mode " << int(m) << " f " << f << " error dB " << 10 * std::log10(e / ref + 1e-30));
            REQUIRE(10 * std::log10(e / ref + 1e-30) < -60.0);
        }
}

TEST_CASE("psola: shifts land on the target pitch", "[psola]") {
    const double sr = 48000;
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix})
        for (double f : {110.0, 220.0, 440.0})
            for (int st : {-3, -1, 1, 3}) {
                const VowelSpec s = steadyVowel(f, 0.8);
                const auto x = vowel(sr, s);
                const float r = std::pow(2.0f, st / 12.0f);
                const auto y = shift(sr, x, s, m, true, [r](double) { return r; });
                const double got = steadyF0(y, sr, 0.25, 0.4);
                INFO("mode " << int(m) << " f " << f << " st " << st << " got " << got);
                REQUIRE(std::fabs(cents(got, f * r)) < 5.0);
            }
}

TEST_CASE("psola: formants preserved, or moved when formant is off", "[psola]") {
    const double sr = 48000;
    const VowelSpec s = steadyVowel(220.0, 0.8);
    const auto x = vowel(sr, s);
    const int n = 16384;
    const auto ex = envelopeDb(x.data() + (size_t)(0.25 * sr), n, sr);
    auto dist = [&](QualityMode m, bool formant, int st) {
        const float r = std::pow(2.0f, st / 12.0f);
        const auto y = shift(sr, x, s, m, formant, [r](double) { return r; });
        return envelopeDistanceDb(ex, envelopeDb(y.data() + (size_t)(0.25 * sr), n, sr));
    };
    for (int st : {-3, -1, 1, 3}) {
        const double d = dist(QualityMode::Mix, true, st);
        INFO("mix st " << st << " formant-on distance " << d);
        REQUIRE(d <= 2.0);
    }
    const double off = dist(QualityMode::Mix, false, 3);
    INFO("mix formant-off distance " << off);
    REQUIRE(off >= 3.0);
    // Tracking resamples each period: formants follow the (normally small) correction.
    for (int st : {-1, 1}) {
        const double d = dist(QualityMode::Tracking, true, st);
        INFO("tracking st " << st << " distance " << d);
        REQUIRE(d <= 3.0);
    }
}

TEST_CASE("psola: level is preserved", "[psola]") {
    const double sr = 48000;
    const VowelSpec s = steadyVowel(220.0, 0.8);
    const auto x = vowel(sr, s);
    const double ref = rmsDb(x.data() + (size_t)(0.2 * sr), (int)(0.5 * sr));
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix})
        for (int st : {-3, -1, 1, 3}) {
            const float r = std::pow(2.0f, st / 12.0f);
            const auto y = shift(sr, x, s, m, true, [r](double) { return r; });
            const double got = rmsDb(y.data() + (size_t)(0.2 * sr), (int)(0.5 * sr));
            INFO("mode " << int(m) << " st " << st << " delta dB " << got - ref);
            REQUIRE(std::fabs(got - ref) < 0.5);
        }
}

TEST_CASE("psola: ratio steps do not click", "[psola]") {
    const double sr = 48000;
    for (double f : {110.0, 220.0, 440.0}) {
        const VowelSpec s = steadyVowel(f, 1.2);
        const auto x = vowel(sr, s);
        for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
            const auto y = shift(sr, x, s, m, true, [](double t) { return (int(t / 0.2) % 2) ? std::pow(2.0f, 1 / 12.0f) : 1.0f; });
            const int c = countClicks(y.data() + (size_t)(0.1 * sr), (int)(1.0 * sr), sr);
            INFO("mode " << int(m) << " f " << f << " clicks " << c);
            REQUIRE(c == 0);
        }
    }
}

TEST_CASE("psola: block size does not change output", "[psola]") {
    const double sr = 48000;
    VowelSpec s = steadyVowel(180.0, 0.6);
    s.vibratoHz = 5; s.vibratoCents = 40;
    const auto x = vowel(sr, s);
    auto ratio = [](double t) { return std::pow(2.0f, float(0.5 * std::sin(6.0 * t)) / 12.0f); };
    for (QualityMode m : {QualityMode::Tracking, QualityMode::Mix}) {
        const auto ref = shift(sr, x, s, m, true, ratio, 4096);
        for (int block : {1, 13}) {
            const auto y = shift(sr, x, s, m, true, ratio, block);
            for (size_t i = 0; i < y.size(); ++i) REQUIRE(y[i] == ref[i]);
        }
    }
}

