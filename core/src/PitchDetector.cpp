#include <perde/PitchDetector.h>

#include <algorithm>
#include <cmath>

// Tuned constants (see tests/test_pitch_detector.cpp):
//   analysis rate      ~16 kHz (decimation D = floor(sr / 16000))
//   hop                24 decimated samples (~1.5 ms)
//   window W           = tauMax decimated samples
//   YIN threshold      0.15 (first dip below, then descend to its minimum)
//   voicing            enter 0.20 / leave 0.30 on CMNDF minimum, RMS gate -55 dBFS
//   sub-harmonic check d'(2 tau) < 0.5 d'(tau) and d'(tau) > 0.08  ->  true pitch is below range: unvoiced
//   octave guard       an octave jump must persist 40 ms before it is accepted
//   smoothing          median of 3 consecutive estimates

namespace perde {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr float kYinThreshold = 0.15f;
constexpr float kEnter = 0.20f, kLeave = 0.30f;
constexpr float kRmsGateDb = -55.0f;
} // namespace

void PitchDetector::prepare(double sampleRate, VoiceRange r, QualityMode m) {
    sr = sampleRate;
    range = r;
    mode = m;
    decim = std::max(1, static_cast<int>(std::floor(sr / 16000.0)));
    srD = sr / decim;
    hopD = 24;
    hopFull = hopD * decim;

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
    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
        if (cmnd[static_cast<size_t>(tau)] < kYinThreshold) { best = localMinFrom(tau, tauMax); break; }
    if (best < 0) {
        best = tauMin;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (cmnd[static_cast<size_t>(tau)] < cmnd[static_cast<size_t>(best)]) best = tau;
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

    // Sub-harmonic check: a much deeper dip at twice the lag means we picked the octave above the true
    // pitch. If twice the lag is still inside the range, use it; otherwise the true pitch is below the
    // range and the frame is treated as unvoiced (never reported an octave up).
    bool belowRange = false;
    if (aper > 0.08f && 2 * best + 1 < len - window) {
        const double meanD = sumAll / (tauMax + 1);
        if (2 * best + 1 <= tauMax) {
            const int t2 = localMinFrom(std::max(tauMin, 2 * best - 2), std::min(tauMax, 2 * best + 2));
            if (cmnd[static_cast<size_t>(t2)] < 0.5f * aper) {
                best = t2;
                aper = cmnd[static_cast<size_t>(t2)];
                tau = refine(t2);
            }
        } else {
            const float d2 = std::min({dAt(2 * best - 1), dAt(2 * best), dAt(2 * best + 1)});
            const float cm2 = meanD > 0 ? static_cast<float>(d2 / meanD) : 1.0f;
            if (cm2 < 0.5f * aper) belowRange = true;
        }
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
