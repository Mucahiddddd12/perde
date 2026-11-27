#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include "support/Analysis.h"
#include "support/SignalGen.h"

using namespace perde::test;

TEST_CASE("support: measureF0 on sine", "[support]") {
    const double sr = 48000;
    auto x = sine(sr, 220.0, 1.0);
    REQUIRE(std::fabs(cents(measureF0(x.data(), (int)x.size(), sr, 50, 1000), 220.0)) < 0.5);
}

TEST_CASE("support: measureF0 on vowel", "[support]") {
    const double sr = 48000;
    auto x = vowel(sr, steadyVowel(110.0, 1.0));
    REQUIRE(std::fabs(cents(measureF0(x.data() + 4800, 24000, sr, 50, 1000), 110.0)) < 1.0);
}

TEST_CASE("support: vibrato curve", "[support]") {
    VowelSpec s = steadyVowel(220.0, 1.0);
    s.vibratoHz = 5.5; s.vibratoCents = 50;
    double lo = 1e9, hi = -1e9;
    for (int i = 0; i < 1000; ++i) {
        const double c = cents(trueF0At(s, i / 1000.0), 220.0);
        lo = std::min(lo, c); hi = std::max(hi, c);
    }
    REQUIRE(std::fabs((hi - lo) - 100.0) < 1.0);
}

TEST_CASE("support: click counter", "[support]") {
    const double sr = 48000;
    auto x = sine(sr, 220.0, 0.5);
    REQUIRE(countClicks(x.data(), (int)x.size(), sr) == 0);
    const int peak = (int)std::lround(sr / 220.0 * 20.25);   // a positive peak of the sine
    x[peak] = -x[peak];
    REQUIRE(countClicks(x.data(), (int)x.size(), sr) == 1);
    for (double f : {110.0, 220.0, 440.0}) {
        auto v = vowel(sr, steadyVowel(f, 0.5));
        REQUIRE(countClicks(v.data(), (int)v.size(), sr) == 0);
    }
}

TEST_CASE("support: envelope distance", "[support]") {
    const double sr = 48000;
    // Flat (impulse) source: the true envelope is the formant filter alone, independent of f0.
    auto flat = [&](double f, char v) { auto s = steadyVowel(f, 0.5, v); s.flatSource = true; return vowel(sr, s); };
    auto a110 = flat(110.0, 'a');
    auto a220 = flat(220.0, 'a');
    auto i110 = flat(110.0, 'i');
    const int n = 8192;
    auto ea = envelopeDb(a110.data() + 4800, n, sr);
    auto eb = envelopeDb(a220.data() + 4800, n, sr);
    auto ei = envelopeDb(i110.data() + 4800, n, sr);
    REQUIRE(envelopeDistanceDb(ea, eb) < 2.0);
    REQUIRE(envelopeDistanceDb(ea, ei) > 4.0);
}
