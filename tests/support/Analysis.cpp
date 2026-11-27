#include "Analysis.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace perde::test {
namespace {
constexpr double kPi = 3.14159265358979323846;
using cd = std::complex<double>;

void fft(std::vector<cd>& a, bool inverse) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = 2 * kPi / double(len) * (inverse ? 1 : -1);
        const cd wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            cd w(1);
            for (size_t k = 0; k < len / 2; ++k) {
                const cd u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl;
            }
        }
    }
    if (inverse) for (auto& v : a) v /= double(n);
}

// Keep cepstral coefficients |q| <= order (real, symmetric log spectrum in/out).
std::vector<double> lifter(const std::vector<double>& logSpec, int order) {
    const size_t n = logSpec.size();
    std::vector<cd> c(logSpec.begin(), logSpec.end());
    fft(c, true);
    for (size_t q = 0; q < n; ++q) {
        const size_t dq = std::min(q, n - q);
        if (int(dq) > order) c[q] = 0;
    }
    fft(c, false);
    std::vector<double> out(n);
    for (size_t i = 0; i < n; ++i) out[i] = c[i].real();
    return out;
}
} // namespace

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }

double rmsDb(const float* x, int len) {
    double e = 0;
    for (int i = 0; i < len; ++i) e += double(x[i]) * x[i];
    return 10.0 * std::log10(std::max(1e-30, e / std::max(1, len)));
}

double measureF0(const float* x, int len, double sr, double minHz, double maxHz) {
    const int tmin = std::max(2, int(std::floor(sr / maxHz)));
    const int tmax = int(std::ceil(sr / minHz));
    const int n = len - tmax - 2;
    if (n <= 0) return 0;
    std::vector<double> r(tmax + 3, 0.0);
    for (int t = tmin - 1; t <= tmax + 1; ++t) {
        double xy = 0, xx = 0, yy = 0;
        for (int i = 0; i < n; ++i) { xy += double(x[i]) * x[i + t]; xx += double(x[i]) * x[i]; yy += double(x[i + t]) * x[i + t]; }
        r[t] = xy / std::sqrt(std::max(1e-30, xx * yy));
    }
    double m = -1;
    for (int t = tmin; t <= tmax; ++t) m = std::max(m, r[t]);
    int best = -1;
    for (int t = tmin; t <= tmax; ++t)
        if (r[t] >= 0.9 * m && r[t] >= r[t - 1] && r[t] >= r[t + 1]) { best = t; break; }
    if (best < 0) return 0;
    const double a = r[best - 1], b = r[best], c = r[best + 1];
    const double den = a - 2 * b + c;
    const double p = std::fabs(den) > 1e-15 ? 0.5 * (a - c) / den : 0.0;
    return sr / (best + p);
}

std::vector<double> envelopeDb(const float* x, int len, double sr) {
    size_t nfft = 1;
    while (nfft < size_t(len)) nfft <<= 1;
    std::vector<cd> spec(nfft, 0.0);
    for (int i = 0; i < len; ++i) spec[i] = x[i] * (0.5 - 0.5 * std::cos(2 * kPi * i / (len - 1)));
    fft(spec, false);
    std::vector<double> a(nfft);
    for (size_t i = 0; i < nfft; ++i) a[i] = std::log(std::abs(spec[i]) + 1e-9);
    const int order = std::max(8, int(0.0012 * sr));
    std::vector<double> env = lifter(a, order);
    for (int it = 0; it < 40; ++it) {
        for (size_t i = 0; i < nfft; ++i) a[i] = std::max(a[i], env[i]);
        env = lifter(a, order);
    }
    std::vector<double> bands(64);
    for (int b = 0; b < 64; ++b) {
        const double f = 100.0 * std::pow(50.0, b / 63.0);
        const double bin = f / sr * nfft;
        const size_t k = size_t(bin);
        const double fr = bin - k;
        bands[b] = 20.0 / std::log(10.0) * (env[k] * (1 - fr) + env[k + 1] * fr);
    }
    return bands;
}

double envelopeDistanceDb(const std::vector<double>& a, const std::vector<double>& b) {
    const size_t n = std::min(a.size(), b.size());
    if (n == 0) return 0;
    double mean = 0;
    for (size_t i = 0; i < n; ++i) mean += a[i] - b[i];
    mean /= n;
    double d = 0;
    for (size_t i = 0; i < n; ++i) d += std::fabs(a[i] - b[i] - mean);
    return d / n;
}

int countClicks(const float* x, int len, double sr) {
    if (len < 3) return 0;
    std::vector<double> d2(len, 0.0), pre(len + 1, 0.0);
    for (int i = 1; i < len - 1; ++i) d2[i] = double(x[i + 1]) - 2.0 * x[i] + x[i - 1];
    for (int i = 0; i < len; ++i) pre[i + 1] = pre[i] + d2[i] * d2[i];
    const int half = std::max(4, int(0.005 * sr));      // 10 ms window
    const int guard = std::max(1, int(0.0005 * sr));    // exclude +-0.5 ms around the sample
    const int merge = std::max(1, int(0.001 * sr));
    int clicks = 0, last = -merge - 1;
    for (int i = 1; i < len - 1; ++i) {
        const int a = std::max(0, i - half), b = std::min(len, i + half + 1);
        const int ga = std::max(a, i - guard), gb = std::min(b, i + guard + 1);
        const double e = (pre[b] - pre[a]) - (pre[gb] - pre[ga]);
        const int cnt = (b - a) - (gb - ga);
        const double rms = std::sqrt(e / std::max(1, cnt));
        if (std::fabs(d2[i]) > std::max(12.0 * rms, 2e-4)) {
            if (i - last > merge) ++clicks;
            last = i;
        }
    }
    return clicks;
}

} // namespace perde::test
