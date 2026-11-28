#pragma once
// Deterministic synthetic test signals. Independent of the Perde core.
#include <cstdint>
#include <utility>
#include <vector>

namespace perde::test {

/** Small portable RNG (same sequence on every compiler/OS). */
class Rng {
public:
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uniform() { return (next() >> 8) * (1.0 / 16777216.0); }          // [0,1)
    double gauss();                                                            // N(0,1)
private:
    uint32_t s;
    bool hasSpare = false;
    double spare = 0;
};

std::vector<float> sine(double sr, double hz, double seconds, float amp = 0.5f);

struct VowelSpec {
    std::vector<std::pair<double, double>> f0Points; ///< (time s, Hz); interpolated linearly in cents
    double seconds = 1.0;
    double vibratoHz = 0, vibratoCents = 0;
    double jitter = 0, shimmer = 0;                   ///< relative std-dev per period
    double snrDb = 1e9;                               ///< additive white noise
    char vowel = 'a';                                 ///< a e i o u
    float amp = 0.5f;                                 ///< peak level before noise
    uint32_t seed = 1;
    bool flatSource = false;                          ///< impulse-train source (flat spectrum) instead of Rosenberg pulses
    /// Singers' resonance tuning: when f0 rises above the vowel's first formant, F1 follows it
    /// (F1 = 1.05 f0, F2 kept 1.3x above). Without it a fixed F1 below f0 rings at sub-harmonics.
    bool formantTuning = false;
};

/** Rosenberg glottal pulses through 4 formant resonators + radiation. */
std::vector<float> vowel(double sr, const VowelSpec& spec);

/** Convenience: steady vowel at one f0. */
VowelSpec steadyVowel(double hz, double seconds, char v = 'a');

/** White Gaussian noise, optionally 2nd-order high-passed. Peak-normalised to amp. */
std::vector<float> noise(double sr, double seconds, float amp, uint32_t seed, double highpassHz = 0);

/** Intended instantaneous f0 (incl. vibrato, excl. jitter) at time t. */
double trueF0At(const VowelSpec& spec, double t);

} // namespace perde::test
