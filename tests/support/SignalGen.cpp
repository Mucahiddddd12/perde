#include "SignalGen.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace perde::test {
namespace {
constexpr double kPi = 3.14159265358979323846;

struct Formant { double f, bw; };
std::array<Formant, 4> formantsFor(char v) {
    switch (v) {
        case 'e': return {{{530, 60}, {1840, 90}, {2480, 120}, {3400, 150}}};
        case 'i': return {{{270, 60}, {2290, 90}, {3010, 120}, {3700, 150}}};
        case 'o': return {{{570, 60}, {840, 90}, {2410, 120}, {3400, 150}}};
        case 'u': return {{{300, 60}, {870, 90}, {2240, 120}, {3400, 150}}};
        default:  return {{{730, 60}, {1090, 90}, {2440, 120}, {3400, 150}}};
    }
}

double baseF0(const VowelSpec& s, double t) {
    const auto& p = s.f0Points;
    if (p.empty()) return 220.0;
    if (t <= p.front().first || p.size() == 1) return p.front().second;
    if (t >= p.back().first) return p.back().second;
    for (size_t i = 1; i < p.size(); ++i) {
        if (t <= p[i].first) {
            const double a = (t - p[i - 1].first) / std::max(1e-12, p[i].first - p[i - 1].first);
            return p[i - 1].second * std::pow(p[i].second / p[i - 1].second, a);
        }
    }
    return p.back().second;
}

void normalisePeak(std::vector<float>& x, float amp) {
    float peak = 0;
    for (float v : x) peak = std::max(peak, std::fabs(v));
    if (peak > 0) for (float& v : x) v *= amp / peak;
}
} // namespace

double Rng::gauss() {
    if (hasSpare) { hasSpare = false; return spare; }
    double u, v, s2;
    do { u = 2 * uniform() - 1; v = 2 * uniform() - 1; s2 = u * u + v * v; } while (s2 >= 1 || s2 == 0);
    const double m = std::sqrt(-2 * std::log(s2) / s2);
    spare = v * m; hasSpare = true;
    return u * m;
}

std::vector<float> sine(double sr, double hz, double seconds, float amp) {
    std::vector<float> x(static_cast<size_t>(seconds * sr));
    for (size_t i = 0; i < x.size(); ++i) x[i] = amp * static_cast<float>(std::sin(2 * kPi * hz * i / sr));
    return x;
}

double trueF0At(const VowelSpec& s, double t) {
    double f = baseF0(s, t);
    if (s.vibratoHz > 0 && s.vibratoCents != 0)
        f *= std::pow(2.0, s.vibratoCents / 1200.0 * std::sin(2 * kPi * s.vibratoHz * t));
    return f;
}

VowelSpec steadyVowel(double hz, double seconds, char v) {
    VowelSpec s;
    s.f0Points = {{0.0, hz}};
    s.seconds = seconds;
    s.vowel = v;
    return s;
}

std::vector<float> vowel(double sr, const VowelSpec& s) {
    const size_t n = static_cast<size_t>(s.seconds * sr);
    std::vector<float> out(n);
    Rng rng(s.seed);
    const double tp = 0.40, tn = 0.16;
    double phase = 0, jit = 1, shim = 1;
    // glottal flow
    std::vector<double> flow(n);
    for (size_t i = 0; i < n; ++i) {
        const double f = trueF0At(s, i / sr) * jit;
        double g = 0;
        if (s.flatSource) g = 0.0;
        else if (phase < tp) g = 0.5 * (1 - std::cos(kPi * phase / tp));
        else if (phase < tp + tn) g = std::cos(kPi * (phase - tp) / (2 * tn));
        flow[i] = g * shim;
        phase += f / sr;
        if (phase >= 1.0) {
            phase -= 1.0;
            if (s.flatSource) flow[i] = shim;
            jit = 1.0 + s.jitter * rng.gauss();
            shim = std::max(0.0, 1.0 + s.shimmer * rng.gauss());
        }
    }
    // formant cascade
    auto fms = formantsFor(s.vowel);
    if (s.formantTuning) {
        const double f0 = trueF0At(s, 0.0);
        if (fms[0].f < 1.05 * f0) fms[0].f = 1.05 * f0;
        if (fms[1].f < 1.3 * fms[0].f) fms[1].f = 1.3 * fms[0].f;
    }
    for (const auto& fm : fms) {
        const double r = std::exp(-kPi * fm.bw / sr);
        const double c = 2 * r * std::cos(2 * kPi * fm.f / sr);
        const double g = 1 - c + r * r;
        double y1 = 0, y2 = 0;
        for (size_t i = 0; i < n; ++i) {
            const double y = g * flow[i] + c * y1 - r * r * y2;
            y2 = y1; y1 = y; flow[i] = y;
        }
    }
    // radiation
    double prev = 0;
    for (size_t i = 0; i < n; ++i) { out[i] = static_cast<float>(flow[i] - 0.97 * prev); prev = flow[i]; }
    normalisePeak(out, s.amp);
    if (s.snrDb < 300) {
        double e = 0;
        for (float v : out) e += double(v) * v;
        const double nr = std::sqrt(e / std::max<size_t>(1, n)) * std::pow(10.0, -s.snrDb / 20.0);
        Rng nrng(s.seed * 7919u + 17u);
        for (float& v : out) v += static_cast<float>(nr * nrng.gauss());
    }
    return out;
}

std::vector<float> noise(double sr, double seconds, float amp, uint32_t seed, double highpassHz) {
    std::vector<float> x(static_cast<size_t>(seconds * sr));
    Rng rng(seed);
    for (float& v : x) v = static_cast<float>(rng.gauss());
    if (highpassHz > 0) { // RBJ 2nd-order Butterworth high-pass
        const double w = 2 * kPi * highpassHz / sr, cw = std::cos(w), al = std::sin(w) / std::sqrt(2.0);
        const double b0 = (1 + cw) / 2, b1 = -(1 + cw), b2 = (1 + cw) / 2, a0 = 1 + al, a1 = -2 * cw, a2 = 1 - al;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (float& v : x) {
            const double y = (b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
            x2 = x1; x1 = v; y2 = y1; y1 = y; v = static_cast<float>(y);
        }
    }
    normalisePeak(x, amp);
    return x;
}

} // namespace perde::test
