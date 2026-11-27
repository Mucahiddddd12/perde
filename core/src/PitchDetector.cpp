#include <perde/PitchDetector.h>

#include <algorithm>
#include <cmath>

// Tuned constants (see tests/test_pitch_detector.cpp):
//   analysis rate      ~16 kHz (decimation D = floor(sr / 16000))
//   hop                24 decimated samples (~1.5 ms)
//   window W           = tauMax decimated samples
//   period choice      deepest CMNDF dip, then the shortest divisor lag (1/k) within 3.5x + 0.05 of it
//   voicing            enter 0.20 / leave 0.30 on CMNDF minimum, RMS gate -55 dBFS
//   below-range check  d'(2 tau) < 0.5 d'(tau), 2 tau beyond the range  ->  unvoiced
//   octave guard       an octave jump must persist 40 ms before it is accepted
//   smoothing          median of 3 consecutive estimates

namespace perde {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr float kDivisorSlack = 0.05f;     // a divisor lag may be 3.5x + this worse than the deepest dip
constexpr float kEnter = 0.20f, kLeave = 0.30f;
constexpr float kRmsGateDb = -55.0f;
} // namespace

void PitchDetector::prepare(double sampleRate, VoiceRange r, QualityMode m) {
    sr = sampleRate;
    range = r;
    mode = m;
    hopD = 24;
    hopFull = hopFor(sr);
    decim = hopFull / hopD;
    srD = sr / decim;

    fir.clear();
    firDelay = 0;
    if (decim > 1) {
        const int L = 16 * decim + 1, M = (L - 1) / 2;
        const double fc = 0.4 / decim;
        fir.resize(L);
        double sum = 0;
        for (int n = 0; n < L; ++n) {
            const double t = n - M;
            const double s = t == 0 ? 2 * fc : std::sin(2 * kPi * fc * t) / (kPi * t);
            const double w = 0.42 - 0.5 * std::cos(2 * kPi * n / (L - 1)) + 0.08 * std::cos(4 * kPi * n / (L - 1));
            fir[n] = static_cast<float>(s * w);
            sum += fir[n];
        }
        for (float& h : fir) h = static_cast<float>(h / sum);
        firDelay = M;
    }
    firHist.assign(fir.size() * 2 + 2, 0.0f);

    tauMax = static_cast<int>(std::ceil(srD / range.minHz)) + 1;
    tauMin = std::max(2, static_cast<int>(std::floor(srD / range.maxHz)));
    window = tauMax;
    const int need = window + 2 * tauMax + 4;
    dec.prepare(need + hopD + 8);
    diff.assign(static_cast<size_t>(tauMax + 2), 0.0f);
    cmnd.assign(static_cast<size_t>(tauMax + 2), 1.0f);
    seg.assign(static_cast<size_t>(need), 0.0f);
    spanFull = need * decim + firDelay;
    holdHops = static_cast<int>(std::ceil(0.040 * srD / hopD));
    reset();
}

void PitchDetector::reset() {
    std::fill(firHist.begin(), firHist.end(), 0.0f);
    firPos = 0;
    decimPhase = 0;
    fullCount = 0;
    decCount = 0;
    dec.reset(0);
    sinceHop = 0;
    voiced = false;
    trackedTau = 0;
    octaveHold = 0;
    histCount = 0;
}

int PitchDetector::process(const float* mono, int n, PitchEstimate* out, int maxOut) {
    int written = 0;
    const int L = static_cast<int>(fir.size());
    for (int i = 0; i < n; ++i) {
        const float x = std::isfinite(mono[i]) ? mono[i] : 0.0f;
        ++fullCount;
        float y = x;
        if (decim > 1) {
            firHist[static_cast<size_t>(firPos)] = x;
            firHist[static_cast<size_t>(firPos + L)] = x;
            firPos = (firPos + 1) % L;
            if (++decimPhase < decim) continue;
            decimPhase = 0;
            const float* h = firHist.data() + firPos;
            float acc = 0;
            for (int k = 0; k < L; ++k) acc += fir[static_cast<size_t>(k)] * h[k];
            y = acc;
        }
        dec.push(y);
        ++decCount;
        if (++sinceHop < hopD) continue;
        sinceHop = 0;
        PitchEstimate raw;
        analyse(raw);
        // median-of-3 smoothing, emitted one hop late with the middle estimate's centre
        hist[0] = hist[1];
        hist[1] = hist[2];
        hist[2] = raw;
        if (histCount < 3) ++histCount;
        if (histCount < 3) continue;
        PitchEstimate e = hist[1];
        if (hist[0].voiced && hist[1].voiced && hist[2].voiced) {
            float a = hist[0].hz, b = hist[1].hz, c = hist[2].hz;
            e.hz = std::max(std::min(a, b), std::min(std::max(a, b), c));
        }
        if (written < maxOut) out[written++] = e;
    }
    return written;
}

void PitchDetector::analyse(PitchEstimate& e) {
    const int64_t newest = dec.end() - 1;
    // full-rate time of the newest decimated sample
    const int64_t tNewest = decCount * decim - 1 - firDelay;
    const int len = static_cast<int>(seg.size());
    e.voiced = false;
    e.hz = 0;
    e.confidence = 0;
    e.center = tNewest - static_cast<int64_t>((window + tauMax) * 0.5 * decim);
    if (decCount < len) { voiced = false; trackedTau = 0; return; }

    for (int i = 0; i < len; ++i) seg[static_cast<size_t>(i)] = dec.atUnchecked(newest - (len - 1) + i);
    const float* a = seg.data() + (len - window);   // newest W samples

    double energy = 0;
    for (int j = 0; j < window; ++j) energy += double(a[j]) * a[j];
    const double rmsDb = 10.0 * std::log10(std::max(1e-20, energy / window));

    auto dAt = [&](int tau) {
        float acc = 0;
        const float* b = a - tau;
        for (int j = 0; j < window; ++j) { const float d = a[j] - b[j]; acc += d * d; }
        return acc;
    };

    cmnd[0] = 1.0f;
    double running = 0, sumAll = 0;
    for (int tau = 1; tau <= tauMax + 1; ++tau) {
        diff[static_cast<size_t>(tau)] = dAt(tau);
        running += diff[static_cast<size_t>(tau)];
        sumAll += diff[static_cast<size_t>(tau)];
        cmnd[static_cast<size_t>(tau)] = running > 0 ? static_cast<float>(diff[static_cast<size_t>(tau)] * tau / running) : 1.0f;
    }

    auto localMinFrom = [&](int tau, int hi) {
        while (tau + 1 <= hi && cmnd[static_cast<size_t>(tau + 1)] < cmnd[static_cast<size_t>(tau)]) ++tau;
        return tau;
    };
    // Period choice: the deepest dip, then the shortest lag that divides it (1/k, k >= 2) whose dip is
    // not much worse. Irregular or breathy voices often dip slightly deeper at twice the period, so
    // taking the deepest dip alone goes an octave low; requiring a much worse dip before rejecting the
    // shorter lag keeps strong-second-harmonic vowels from going an octave high (3.5x + 0.05).
    int best = tauMin;
    for (int t = tauMin; t <= tauMax; ++t)
        if (cmnd[static_cast<size_t>(t)] < cmnd[static_cast<size_t>(best)]) best = t;
    const int kMax = std::max(2, best / std::max(1, tauMin));
    for (int k = kMax; k >= 2; --k) {
        const float target = static_cast<float>(best) / static_cast<float>(k);
        const int lo = std::max(tauMin, static_cast<int>(std::floor(target * 0.94f)));
        const int hi = std::min(tauMax, static_cast<int>(std::ceil(target * 1.06f)));
        if (hi < lo) continue;
        int cand = lo;
        for (int t = lo; t <= hi; ++t)
            if (cmnd[static_cast<size_t>(t)] < cmnd[static_cast<size_t>(cand)]) cand = t;
        const bool isDip = cand > lo && cand < hi;
        if (isDip && cmnd[static_cast<size_t>(cand)] <= 3.5f * cmnd[static_cast<size_t>(best)] + kDivisorSlack) {
            best = cand;
            break;
        }
    }

    auto refine = [&](int tau) {
        if (tau <= 1 || tau >= tauMax + 1) return static_cast<float>(tau);
        const float y0 = cmnd[static_cast<size_t>(tau - 1)], y1 = cmnd[static_cast<size_t>(tau)], y2 = cmnd[static_cast<size_t>(tau + 1)];
        const float den = y0 - 2 * y1 + y2;
        float p = std::fabs(den) > 1e-12f ? 0.5f * (y0 - y2) / den : 0.0f;
        p = std::clamp(p, -0.5f, 0.5f);
        return tau + p;
    };

    float aper = cmnd[static_cast<size_t>(best)];
    float tau = refine(best);

    // Below-range check: a much deeper dip at twice the lag, beyond the search range, means the true
    // pitch is below the voice range; treat the frame as unvoiced (never report it an octave up).
    bool belowRange = false;
    if (aper > 0.08f && 2 * best + 1 > tauMax && 2 * best + 1 < len - window) {
        const double meanD = sumAll / (tauMax + 1);
        const float d2 = std::min({dAt(2 * best - 1), dAt(2 * best), dAt(2 * best + 1)});
        const float cm2 = meanD > 0 ? static_cast<float>(d2 / meanD) : 1.0f;
        if (cm2 < 0.5f * aper) belowRange = true;
    }

    // Octave guard
    if (voiced && trackedTau > 0 && !belowRange) {
        const float c = 1200.0f * std::log2(tau / trackedTau);
        if (std::fabs(std::fabs(c) - 1200.0f) < 50.0f) {
            const int lo = std::max(tauMin, static_cast<int>(std::floor(trackedTau * 0.92f)));
            const int hi = std::min(tauMax, static_cast<int>(std::ceil(trackedTau * 1.08f)));
            int cand = -1;
            for (int t = lo; t <= hi; ++t)
                if (cand < 0 || cmnd[static_cast<size_t>(t)] < cmnd[static_cast<size_t>(cand)]) cand = t;
            if (cand > 0 && cmnd[static_cast<size_t>(cand)] < kLeave && octaveHold < holdHops) {
                ++octaveHold;
                best = cand;
                aper = cmnd[static_cast<size_t>(cand)];
                tau = refine(cand);
            } else {
                octaveHold = 0;
            }
        } else {
            octaveHold = 0;
        }
    }

    const bool isVoiced = rmsDb > kRmsGateDb && !belowRange && (voiced ? aper < kLeave : aper < kEnter);
    voiced = isVoiced;
    e.confidence = std::clamp(1.0f - aper / 0.3f, 0.0f, 1.0f);
    e.center = tNewest - static_cast<int64_t>((window + tau) * 0.5f * decim);
    if (isVoiced) {
        trackedTau = tau;
        e.voiced = true;
        e.hz = static_cast<float>(srD / tau);
    } else {
        trackedTau = 0;
        octaveHold = 0;
        e.confidence = std::min(e.confidence, 0.5f);
    }
}

} // namespace perde
