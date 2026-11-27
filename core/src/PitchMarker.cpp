#include <perde/PitchMarker.h>

#include <algorithm>
#include <cmath>

namespace perde {

void PitchMarker::prepare(double sampleRate, VoiceRange r, QualityMode m) {
    sr = sampleRate;
    range = r;
    mode = m;
    maxPeriod = static_cast<float>(sr / range.minHz);
    pseudoPeriod = static_cast<float>(std::round(0.005 * sr));
    cap = 4096;
    marks.assign(static_cast<size_t>(cap), Mark{});
    reset();
}

void PitchMarker::reset() { head = 0; n = 0; }

void PitchMarker::pushMark(const Mark& m) {
    if (n < cap) {
        marks[static_cast<size_t>((head + n) % cap)] = m;
        ++n;
    } else {
        marks[static_cast<size_t>(head)] = m;
        head = (head + 1) % cap;
    }
}

int PitchMarker::nearest(int64_t pos) const {
    if (n == 0) return -1;
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (mark(mid).pos < pos) lo = mid + 1; else hi = mid;
    }
    if (lo > 0 && std::llabs(mark(lo - 1).pos - pos) <= std::llabs(mark(lo).pos - pos)) return lo - 1;
    return lo;
}

int PitchMarker::latestUsable(int64_t availableEnd) const {
    const float right = grainRightPeriods();
    for (int i = n - 1; i >= 0; --i) {
        const Mark& m = mark(i);
        if (m.pos + static_cast<int64_t>(std::ceil(right * m.period)) <= availableEnd) return i;
    }
    return -1;
}

void PitchMarker::update(const AudioRing& mono, const PitchTrack& track) {
    const int64_t end = mono.end();
    for (int guard = 0; guard < 256; ++guard) {
        Mark prev;
        bool havePrev = n > 0;
        int64_t pred;
        if (havePrev) {
            prev = mark(n - 1);
            pred = prev.pos + static_cast<int64_t>(std::lround(prev.voiced ? prev.period : pseudoPeriod));
        } else {
            pred = mono.begin() + static_cast<int64_t>(std::ceil(maxPeriod)) + 1;
        }
        const bool v = track.voicedAt(pred);
        const float T = v ? std::clamp(track.periodAt(pred, pseudoPeriod), 2.0f, maxPeriod) : pseudoPeriod;

        if (!v) {
            if (pred >= end) return;
            pushMark({pred, pseudoPeriod, false, pred + 1});
            continue;
        }

        // search radius: Tracking keeps lookahead minimal (periods change < 12 % between neighbours)
        const int R = std::max(1, static_cast<int>(std::floor((mode == QualityMode::Tracking ? 0.125f : 0.25f) * T)));
        const int L = std::max(2, static_cast<int>(std::lround(T)));
        const int w = std::max(2, L / 16);

        if (havePrev && prev.voiced) {
            const int64_t need = pred + static_cast<int64_t>(std::ceil(lookaheadPeriods() * T)) + 1;
            if (need > end) return;
            // Correlation alignment against the previous mark's segment.
            const int64_t offB = mode == QualityMode::Tracking ? prev.pos - L : prev.pos - L / 2;
            const int64_t offShift = mode == QualityMode::Tracking ? -L : -L / 2;
            double bb = 0;
            for (int k = 0; k < L; ++k) { const double b = mono.at(offB + k); bb += b * b; }
            auto score = [&](int64_t c) {
                double ab = 0, aa = 0;
                const int64_t offA = c + offShift;
                for (int k = 0; k < L; ++k) {
                    const double a = mono.at(offA + k);
                    ab += a * mono.at(offB + k);
                    aa += a * a;
                }
                return ab / std::sqrt(std::max(1e-30, aa * bb));
            };
            const int64_t lo = std::max(pred - R, prev.pos + static_cast<int64_t>(std::ceil(0.5f * T)));
            const int64_t hi = pred + R;
            const int step = std::max(1, static_cast<int>(T / 100.0f));
            int64_t best = pred;
            double bestS = -2;
            for (int64_t c = lo; c <= hi; c += step) {
                const double s = score(c);
                if (s > bestS) { bestS = s; best = c; }
            }
            if (step > 1) {
                const int64_t a = std::max(lo, best - step), b = std::min(hi, best + step);
                for (int64_t c = a; c <= b; ++c) {
                    const double s = score(c);
                    if (s > bestS) { bestS = s; best = c; }
                }
            }
            pushMark({best, std::clamp(track.periodAt(best, T), 2.0f, maxPeriod), true, need});
        } else {
            // Voiced onset. Tracking splices periods, so its marks sit at the quietest point of the
            // cycle (just before a pulse); Mix centres Hann grains on the pulses, so its marks sit at
            // the energy peak. Later marks keep this phase through correlation alignment.
            const int64_t need = pred + static_cast<int64_t>(std::ceil(std::max(lookaheadPeriods() * T, 0.25f * T + w))) + 1;
            if (need > end) return;
            int64_t lo = pred - static_cast<int64_t>(0.75f * T);
            if (havePrev) lo = std::max(lo, prev.pos + 1);
            const int64_t hi = pred + static_cast<int64_t>(0.25f * T);
            const bool wantMin = mode == QualityMode::Tracking;
            int64_t best = pred;
            double bestE = wantMin ? 1e300 : -1.0;
            for (int64_t c = lo; c <= hi; ++c) {
                double e = 0;
                for (int k = -w; k <= w; ++k) { const double s = mono.at(c + k); e += s * s; }
                if (wantMin ? e < bestE : e > bestE) { bestE = e; best = c; }
            }
            pushMark({best, T, true, need});
        }
    }
}

} // namespace perde
