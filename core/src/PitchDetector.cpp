#include <perde/PitchDetector.h>

#include <algorithm>
#include <cmath>

// Tuned constants (see tests/test_pitch_detector.cpp):
//   analysis rate      ~16 kHz (decimation D = floor(sr / 16000))
//   hop                24 decimated samples (~1.5 ms)
//   window W           = 2 tauMax decimated samples (averages jitter and noise over several periods)
//   period choice      deepest CMNDF dip, then the shortest divisor lag s = best/k whose dip is within
//                      1.5x + 0.03 of it, or (up to 0.6) is confirmed by the next multiple (k+1)s
//                      dipping no worse than 3x the deepest
//   voicing            enter 0.20 / leave 0.30 on CMNDF minimum, RMS gate -55 dBFS
//   below-range check  deepest value on the range edge with deeper values past it, or
//                      d'(2 tau) < 0.5 d'(tau) - 0.005 with 2 tau beyond the range  ->  unvoiced
//   octave guard       an octave jump must persist 40 ms before it is accepted
//   smoothing          median of 3 consecutive estimates

namespace perde {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr float kDivisorRel = 1.5f, kDivisorSlack = 0.03f; // a divisor lag may be this much worse than the deepest dip
constexpr float kConfirmLoose = 0.6f;   // ...or up to this, when the next multiple of it confirms the period
constexpr float kConfirmRatio = 3.0f;   // next multiple's raw difference vs the deepest dip's
constexpr float kBelowRatio = 0.5f, kBelowMargin = 0.005f;
constexpr float kEnter = 0.20f, kLeave = 0.30f;
constexpr float kRmsGateDb = -55.0f;
constexpr int kFullEvery = 512;        // hops between full difference-function recomputes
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
    window = 2 * tauMax;
    const int need = window + 2 * tauMax + 4;
    dec.prepare(need + hopD + 8);
    diff.assign(static_cast<size_t>(tauMax + 2), 0.0f);
    dAcc.assign(static_cast<size_t>(tauMax + 2), 0.0);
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
    accValid = false;
    hopsSinceFull = 0;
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
    if (decCount < len) { voiced = false; trackedTau = 0; accValid = false; return; }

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

    // Difference function, updated incrementally: each hop adds the hopD newest terms and drops the
    // hopD that left the window (O(hop x tauMax) instead of O(window x tauMax)). It is recomputed in
    // full every kFullEvery hops so rounding cannot accumulate; the schedule depends only on the
    // sample count, so estimates stay block-size invariant.
    const int oldest = len - window - hopD - (tauMax + 1);
    if (!accValid || hopsSinceFull >= kFullEvery || oldest < 0) {
        for (int tau = 1; tau <= tauMax + 1; ++tau) {
            double acc = 0;
            const float* b = a - tau;
            for (int j = 0; j < window; ++j) { const double d = double(a[j]) - b[j]; acc += d * d; }
            dAcc[static_cast<size_t>(tau)] = acc;
        }
        accValid = true;
        hopsSinceFull = 0;
    } else {
        const float* in = seg.data() + (len - hopD);                  // terms entering the window
        const float* out = seg.data() + (len - window - hopD);        // terms leaving it
        for (int tau = 1; tau <= tauMax + 1; ++tau) {
            double acc = 0;
            for (int j = 0; j < hopD; ++j) {
                const double di = double(in[j]) - in[j - tau], dout = double(out[j]) - out[j - tau];
                acc += di * di - dout * dout;
            }
            dAcc[static_cast<size_t>(tau)] = std::max(0.0, dAcc[static_cast<size_t>(tau)] + acc);
        }
        ++hopsSinceFull;
    }

    cmnd[0] = 1.0f;
    double running = 0, sumAll = 0;
    for (int tau = 1; tau <= tauMax + 1; ++tau) {
        diff[static_cast<size_t>(tau)] = static_cast<float>(dAcc[static_cast<size_t>(tau)]);
        running += diff[static_cast<size_t>(tau)];
        sumAll += diff[static_cast<size_t>(tau)];
        cmnd[static_cast<size_t>(tau)] = running > 0 ? static_cast<float>(diff[static_cast<size_t>(tau)] * tau / running) : 1.0f;
    }

    // Period choice. Start from the deepest dip; then prefer the shortest lag s that divides it (best/k).
    // s wins when its own dip is nearly as deep, or when the next multiple (k+1)s is about as periodic
    // as k s: a true period repeats at every multiple, whereas a strong second harmonic (best = 2s,
    // H2 dominant) leaves (k+1)s = 1.5 x the true period badly mismatched.
    int best = tauMin;
    for (int t = tauMin; t <= tauMax; ++t)
        if (cmnd[static_cast<size_t>(t)] < cmnd[static_cast<size_t>(best)]) best = t;

    // Range edge: the deepest value sitting on the long end of the range is a slope, not a dip, when
    // the signal keeps getting more periodic past the range: the true period is below the voice range.
    const double meanD = sumAll / (tauMax + 1);
    auto normD = [&](int t) { return meanD > 0 ? static_cast<float>(dAt(t) / meanD) : 1.0f; };
    bool belowRange = false;
    if (best >= tauMax - 1) {
        const int far = std::min(len - window - 2, static_cast<int>(tauMax * 1.2f));
        float m = 9.0f;
        for (int t = tauMax + 2; t <= far; ++t) m = std::min(m, normD(t));
        belowRange = m < cmnd[static_cast<size_t>(best)];
    }

    const float accept = kDivisorRel * cmnd[static_cast<size_t>(best)] + kDivisorSlack;
    const int kMax = std::max(2, best / std::max(1, tauMin));
    for (int k = kMax; k >= 2 && !belowRange; --k) {
        const float target = static_cast<float>(best) / static_cast<float>(k);
        const int lo = std::max(tauMin, static_cast<int>(std::floor(target * 0.94f)));
        const int hi = std::min(tauMax, static_cast<int>(std::ceil(target * 1.06f)));
        if (hi < lo) continue;
        int cand = lo;
        for (int t = lo; t <= hi; ++t)
            if (cmnd[static_cast<size_t>(t)] < cmnd[static_cast<size_t>(cand)]) cand = t;
        if (cand <= lo || cand >= hi) continue;                 // not a dip
        const float c = cmnd[static_cast<size_t>(cand)];
        bool ok = c <= accept;
        if (!ok && c <= kConfirmLoose) {
            const int next = (k + 1) * cand;
            if (next + 1 < len - window) {
                const float dk = std::min({dAt(best - 1), dAt(best), dAt(best + 1)});
                const float dn = std::min({dAt(next - 1), dAt(next), dAt(next + 1)});
                ok = dn <= kConfirmRatio * dk;
            }
        }
        if (ok) { best = cand; break; }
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
    if (!belowRange && 2 * best + 1 > tauMax && 2 * best + 1 < len - window) {
        const float cm2 = std::min({normD(2 * best - 1), normD(2 * best), normD(2 * best + 1)});
        if (cm2 < kBelowRatio * aper - kBelowMargin) belowRange = true;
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
