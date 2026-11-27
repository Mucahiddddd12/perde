#include <perde/PsolaShifter.h>

#include <algorithm>
#include <cmath>

// Grain geometry (u = output time relative to the synthesis mark s, T = analysis period,
// Ts = synthesis spacing = analysis spacing / r, k = input read rate: 1 formant-preserving, r formant-off):
//   Mix:      Hann halves: right half-length hR = min(max(d, Ts), 1.5 d) with d the exact distance to the
//             next analysis mark and Ts = d / r the next synthesis spacing; the left half reuses the
//             previous grain's hR, so consecutive grains share their cross-fade (exact COLA at ratio 1).
//   Tracking: marks sit at the quiet point just before each glottal pulse. Each grain takes the input
//             span from the previously used mark to its own mark (one period; a repeated or skipped period
//             when the mapping slips) and resamples it to Ts = span / r, so it fills output [s_prev, s].
//             Joins are raised-cosine cross-fades of +-T/8 centred on s_prev: consecutive grains are
//             complementary whatever the ratios, and input-contiguous when no period is repeated or
//             skipped. Formants follow the ratio (about 3 % for a 50-cent correction). A grain only reads
//             input up to a + T/8 r, which keeps latency at ~1.25 T.
// Mix output = sum(w * grain); Tracking output = sum(w * grain) / max(sum(w), 0.05). A slow level matcher
// (30 ms) then keeps the wet level equal to the dry level. At ratio 1 synthesis marks lock to analysis marks + latency,
// which reproduces the delayed input exactly.

namespace perde {
namespace {
constexpr double kPi = 3.14159265358979323846;

int64_t floorDiv(int64_t a, int64_t b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

inline float hermite(const AudioRing& r, double pos) {
    const double fl = std::floor(pos);
    const int64_t i = static_cast<int64_t>(fl);
    const float f = static_cast<float>(pos - fl);
    const float y1 = r.atUnchecked(i);
    if (f == 0.0f) return y1;
    const float y0 = r.atUnchecked(i - 1), y2 = r.atUnchecked(i + 1), y3 = r.atUnchecked(i + 2);
    const float c1 = 0.5f * (y2 - y0);
    const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
    return ((c3 * f + c2) * f + c1) * f + y1;
}
} // namespace

int PsolaShifter::requiredLatency(QualityMode m, float maxPeriod, int hop) {
    const double T = maxPeriod;
    if (m == QualityMode::Tracking) return static_cast<int>(std::ceil(1.25 * T)) + hop + 8;
    return static_cast<int>(std::ceil(3.5 * T)) + hop + 4;
}

void PsolaShifter::prepare(double sampleRate, float maxPeriod, int maxChannels, int hop) {
    sr = sampleRate;
    maxPer = maxPeriod;
    hopQ = std::max(1, hop);
    maxCh = std::max(1, maxChannels);
    size_t c = 1;
    const size_t need = static_cast<size_t>(8192 + 8 * std::ceil(maxPeriod));
    while (c < need) c <<= 1;
    // Re-preparing with a smaller (or equal) period and channel count reuses the buffers: no allocation.
    if (acc.size() < static_cast<size_t>(maxCh) || wsum.size() < c) {
        acc.assign(static_cast<size_t>(maxCh), std::vector<float>(c, 0.0f));
        wsum.assign(c, 0.0f);
    }
    accMask = static_cast<int64_t>(wsum.size()) - 1;
    reset(0, requiredLatency(mode, maxPer, hopQ));
}

void PsolaShifter::reset(int64_t outputStart, int lat) {
    for (auto& a : acc) std::fill(a.begin(), a.end(), 0.0f);
    std::fill(wsum.begin(), wsum.end(), 0.0f);
    outPos = outputStart;
    latency = lat;
    started = false;
    lastHR = 0;
    eIn = eOut = 0;
    gainNow = 1;
    synthPos = static_cast<double>(outputStart) + (mode == QualityMode::Tracking ? 1.125 * maxPer : leftEstimate());
}

// Mix grains only (Tracking renders in renderTracking).
float PsolaShifter::window(const Grain& g, double u) const {
    const double h = u < 0 ? g.outLeft : g.outRight;
    if (u <= -g.outLeft || u >= g.outRight) return 0.0f;
    return static_cast<float>(0.5 + 0.5 * std::cos(kPi * u / h));
}

double PsolaShifter::leftEstimate() const { return 1.5 * maxPer; }

// Mix grain for mark i. Ts is the spacing to the next synthesis mark.
bool PsolaShifter::makeGrain(const AudioRing& ref, const PitchMarker& marks, int i, int64_t avail, RatioFn ratioAt,
                             const void* ctx, Grain& g) const {
    const Mark& m = marks.mark(i);
    const float T = std::max(2.0f, m.period);
    float r = ratioAt ? ratioAt(ctx, m.pos, avail) : 1.0f;
    if (!(r > 0.0f) || !std::isfinite(r)) r = 1.0f;
    r = std::clamp(r, 0.5f, 2.0f);
    float d = T;   // exact distance to the next analysis mark when it is known
    if (i + 1 < marks.count()) {
        const Mark& nx = marks.mark(i + 1);
        const float sp = static_cast<float>(nx.pos - m.pos);
        if (nx.readyAt <= avail && sp > 0.0f && sp <= 2.5f * maxPer) d = sp;
    }
    g.a = m.pos;
    g.T = T;
    g.r = r;
    g.Ts = d / r;
    g.k = formant ? 1.0f : r;
    g.gain = formant ? 1.0f / std::sqrt(r) : 1.0f;
    g.outRight = std::min(std::max(d, g.Ts), 1.5f * d);
    g.outLeft = (started && lastHR > 0.0f) ? lastHR : g.outRight;
    const double inLeft = g.outLeft * g.k, inRight = g.outRight * g.k;
    if (m.readyAt > avail) return false;
    if (g.a + static_cast<int64_t>(std::ceil(inRight)) + 3 > avail) return false;
    if (g.a - static_cast<int64_t>(std::ceil(inLeft)) - 3 < ref.begin()) return false;
    return true;
}

void PsolaShifter::place(const AudioRing* const* in, int numCh, const Grain& g, double s) {
    // Clip deterministically at the left edge the trigger allowed for (never before outPos).
    const int64_t clip = static_cast<int64_t>(std::floor(s - leftEstimate())) + 1;
    const int64_t o0 = std::max<int64_t>(std::max<int64_t>(outPos, clip), static_cast<int64_t>(std::ceil(s - g.outLeft)));
    const int64_t o1 = static_cast<int64_t>(std::floor(s + g.outRight));
    for (int64_t o = o0; o <= o1; ++o) {
        const double u = static_cast<double>(o) - s;
        const float w = window(g, u);
        if (w <= 0.0f) continue;
        const double p = static_cast<double>(g.a) + u * g.k;
        const size_t idx = static_cast<size_t>(o & accMask);
        const float wg = w * g.gain;
        for (int ch = 0; ch < numCh; ++ch) acc[static_cast<size_t>(ch)][idx] += wg * hermite(*in[ch], p);
        wsum[idx] += w;
    }
}

void PsolaShifter::renderTracking(const AudioRing* const* in, int numCh, const PitchMarker& marks, RatioFn ratioAt,
                                  const void* ctx, int64_t outEnd) {
    const float pseudo = static_cast<float>(std::round(0.005 * sr));
    auto ratioOf = [&](int64_t pos, int64_t avail) {
        float r = ratioAt ? ratioAt(ctx, pos, avail) : 1.0f;
        if (!(r > 0.0f) || !std::isfinite(r)) r = 1.0f;
        return std::clamp(r, 0.5f, 2.0f);
    };
    for (int guard = 0; guard < 100000; ++guard) {
        if (!started) {
            if (synthPos - 1.125 * maxPer > static_cast<double>(outEnd - 1)) break;
            const int64_t avail = floorDiv(static_cast<int64_t>(std::floor(synthPos - 1.125 * maxPer)) + 1, hopQ) * hopQ;
            const int64_t mapped = static_cast<int64_t>(std::llround(synthPos)) - latency;
            bool ok = false;
            for (int j = std::max(0, marks.nearest(mapped)); j >= 0 && j < marks.count(); ++j) {
                const Mark& m = marks.mark(j);
                if (m.pos < mapped) continue;
                const float T = std::max(2.0f, m.period), c = 0.125f * T;
                const float r = ratioOf(m.pos, avail);
                // pretend the previous mark was already used, so this grain locks to mark + latency
                int64_t prevA = m.pos - static_cast<int64_t>(std::llround(T));
                if (j > 0) {
                    const int64_t d = m.pos - marks.mark(j - 1).pos;
                    if (d >= 0.5f * T && d <= 1.5f * T) prevA = marks.mark(j - 1).pos;
                }
                const float span0 = static_cast<float>(m.pos - prevA);
                const double s = static_cast<double>(m.pos + latency);
                const double sPrev = s - span0 / r;
                if (m.readyAt <= avail && m.pos + static_cast<int64_t>(std::ceil(c * r)) + 3 <= avail &&
                    m.pos - static_cast<int64_t>(std::ceil(span0 + c * r)) - 3 >= in[0]->begin() &&
                    sPrev - c >= static_cast<double>(outPos)) {
                    lastS = sPrev; lastC = c; lastA = prevA; lastR = r; lastT = span0;
                    ok = true;
                }
                break;
            }
            if (!ok) { synthPos += hopQ; continue; }
            started = true;
        }
        const double left = lastS - lastC;
        if (left > static_cast<double>(outEnd - 1)) break;
        const int64_t avail = floorDiv(static_cast<int64_t>(std::floor(left)) + 1, hopQ) * hopQ;
        // Candidates: repeat the last period, take its successor (contiguous), or skip one. Pick the one
        // whose output end best matches its input position + latency; fall back to older usable marks.
        const Mark* chosen = nullptr;
        float r = 1.0f, span = 0.0f, c = 0.0f;
        const int last = marks.nearest(lastA);
        auto evaluate = [&](int i, float& outR, float& outSpan, float& outC) -> bool {
            if (i < 0 || i >= marks.count()) return false;
            const Mark& m = marks.mark(i);
            const float T = std::max(2.0f, m.period);
            const float rr = ratioOf(m.pos, avail);
            float sp = T;
            if (m.pos > lastA && i > 0 && marks.mark(i - 1).pos == lastA) {
                const float d = static_cast<float>(m.pos - lastA);   // immediate successor: exact span
                if (d <= 2.5f * maxPer) sp = d;
            }
            const float cc = 0.125f * T;
            if (m.readyAt > avail) return false;
            if (m.pos + static_cast<int64_t>(std::ceil(cc * rr)) + 3 > avail) return false;
            if (m.pos - static_cast<int64_t>(std::ceil(sp + lastC * rr)) - 3 < in[0]->begin()) return false;
            outR = rr; outSpan = sp; outC = cc;
            return true;
        };
        double bestErr = 1e300;
        if (last >= 0 && marks.mark(last).pos == lastA) {
            for (int i = last; i <= last + 2; ++i) {
                float rr, sp, cc;
                if (!evaluate(i, rr, sp, cc)) continue;
                const double err = std::fabs(lastS + sp / rr - latency - static_cast<double>(marks.mark(i).pos));
                if (err < bestErr) { bestErr = err; chosen = &marks.mark(i); r = rr; span = sp; c = cc; }
            }
        }
        if (!chosen) {
            const int64_t mapped = static_cast<int64_t>(std::llround(lastS + lastT / lastR)) - latency;
            for (int i = marks.nearest(mapped); i >= 0; --i) {
                float rr, sp, cc;
                if (evaluate(i, rr, sp, cc)) { chosen = &marks.mark(i); r = rr; span = sp; c = cc; break; }
            }
        }
        if (!chosen) {                       // nothing usable: leave a gap and keep time moving
            lastS += pseudo;
            continue;
        }
        const double s = lastS + span / r;
        const int64_t a = chosen->pos;
        const int64_t o0 = std::max<int64_t>(outPos, static_cast<int64_t>(std::ceil(lastS - lastC)));
        const int64_t o1 = static_cast<int64_t>(std::floor(s + c));
        for (int64_t o = o0; o <= o1; ++o) {
            const double u = static_cast<double>(o);
            double w = 1.0;
            if (u < lastS + lastC) w = 0.5 - 0.5 * std::cos(kPi * (u - (lastS - lastC)) / (2.0 * lastC));
            if (u > s - c) w = std::min(w, 0.5 + 0.5 * std::cos(kPi * (u - (s - c)) / (2.0 * c)));
            if (w <= 0.0) continue;
            const double p = static_cast<double>(a) + (u - s) * r;
            const size_t idx = static_cast<size_t>(o & accMask);
            for (int ch = 0; ch < numCh; ++ch) acc[static_cast<size_t>(ch)][idx] += static_cast<float>(w) * hermite(*in[ch], p);
            wsum[idx] += static_cast<float>(w);
        }
        lastS = s; lastC = c; lastA = a; lastR = r; lastT = span;
    }
}

void PsolaShifter::render(const AudioRing* const* in, int numCh, const PitchMarker& marks, RatioFn ratioAt,
                          const void* ctx, float* const* out, int n) {
    numCh = std::min(numCh, maxCh);
    if (n <= 0) return;
    const int64_t outEnd = outPos + n;
    const float pseudo = static_cast<float>(std::round(0.005 * sr));
    if (mode == QualityMode::Tracking) {
        renderTracking(in, numCh, marks, ratioAt, ctx, outEnd);
    } else {
    auto availFor = [&](double s) {
        return floorDiv(static_cast<int64_t>(std::floor(s - leftEstimate())) + 1, hopQ) * hopQ;
    };
    for (int guard = 0; guard < 100000; ++guard) {
        if (synthPos - leftEstimate() > static_cast<double>(outEnd - 1)) break;
        const int64_t avail = availFor(synthPos);
        const int64_t mapped = static_cast<int64_t>(std::llround(synthPos)) - latency;
        int i = marks.nearest(mapped);
        Grain g{};
        bool ok = false;
        if (i >= 0) {
            if (!started) {
                // Lock to the first mark at or after the mapped position: s = mark + latency. The grain is
                // placed when output reaches it, so it sees all the data (and its successor) it may use.
                bool locked = false;
                for (int j = i; j < marks.count(); ++j) {
                    if (marks.mark(j).pos < mapped) continue;
                    const double s = static_cast<double>(marks.mark(j).pos + latency);
                    if (s - leftEstimate() >= static_cast<double>(outPos)) { synthPos = s; locked = true; }
                    break;
                }
                if (!locked) { synthPos += hopQ; continue; }
                started = true;
                continue;
            }
            for (; i >= 0; --i)
                if (makeGrain(*in[0], marks, i, avail, ratioAt, ctx, g)) { ok = true; break; }
        }
        if (!ok) {                      // nothing usable yet: keep time moving without a grain
            synthPos += started ? pseudo : hopQ;
            continue;
        }
        place(in, numCh, g, synthPos);
        started = true;
        lastHR = g.outRight;
        synthPos += g.Ts;
    }
    }
    const double aE = 1.0 - std::exp(-1.0 / (0.030 * sr));
    for (int j = 0; j < n; ++j) {
        const int64_t o = outPos + j;
        const size_t idx = static_cast<size_t>(o & accMask);
        // Mix: plain overlap-add (Hann grains on the pulses). Tracking: normalise the period-join cross-fades.
        const float w = wsum[idx];
        const float inv = mode == QualityMode::Mix ? 1.0f : 1.0f / std::max(w, 0.05f);
        double pin = 0, pout = 0;
        for (int ch = 0; ch < numCh; ++ch) {
            const float y = acc[static_cast<size_t>(ch)][idx] * inv;
            const float d = in[ch]->at(o - latency);
            out[ch][j] = y;
            pin += double(d) * d;
            pout += double(y) * y;
            acc[static_cast<size_t>(ch)][idx] = 0.0f;
        }
        wsum[idx] = 0.0f;
        if (w > 0.9f) {                       // only learn the level where grains fully cover the output
            eIn += (pin - eIn) * aE;
            eOut += (pout - eOut) * aE;
        }
        const double target = std::clamp(std::sqrt((eIn + 1e-12) / (eOut + 1e-12)), 0.5, 2.0);
        gainNow += (target - gainNow) * aE;
        if (gainNow != 1.0)
            for (int ch = 0; ch < numCh; ++ch) out[ch][j] = static_cast<float>(out[ch][j] * gainNow);
    }
    outPos = outEnd;
}

} // namespace perde
