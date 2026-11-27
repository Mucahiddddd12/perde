#include <perde/PitchTrack.h>

#include <cmath>

namespace perde {

void PitchTrack::prepare(int capacity, double sampleRate) {
    cap = capacity < 2 ? 2 : capacity;
    items.assign(static_cast<size_t>(cap), PitchEstimate{});
    sr = sampleRate;
    reset();
}

void PitchTrack::reset() { head = 0; count = 0; }

void PitchTrack::push(const PitchEstimate& e) {
    if (count < cap) {
        items[static_cast<size_t>((head + count) % cap)] = e;
        ++count;
    } else {
        items[static_cast<size_t>(head)] = e;
        head = (head + 1) % cap;
    }
}

int PitchTrack::lowerIndex(int64_t idx) const {
    int lo = 0, hi = count - 1, ans = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        if (at(mid).center <= idx) { ans = mid; lo = mid + 1; } else hi = mid - 1;
    }
    return ans;
}

int64_t PitchTrack::lastCenter() const { return count ? at(count - 1).center : INT64_MIN; }

float PitchTrack::periodAt(int64_t idx, float fallback) const {
    if (count == 0) return fallback;
    auto per = [&](const PitchEstimate& e) { return static_cast<float>(sr / e.hz); };
    const int i = lowerIndex(idx);
    if (i < 0) return at(0).voiced && at(0).hz > 0 ? per(at(0)) : fallback;
    const PitchEstimate& a = at(i);
    if (i == count - 1) return a.voiced && a.hz > 0 ? per(a) : fallback;
    const PitchEstimate& b = at(i + 1);
    const bool va = a.voiced && a.hz > 0, vb = b.voiced && b.hz > 0;
    if (va && vb) {
        const double span = static_cast<double>(b.center - a.center);
        const double t = span > 0 ? (idx - a.center) / span : 0.0;
        return static_cast<float>(per(a) + (per(b) - per(a)) * t);
    }
    if (va) return per(a);
    if (vb) return per(b);
    return fallback;
}

float PitchTrack::confidenceAt(int64_t idx) const {
    if (count == 0) return 0.0f;
    const int i = lowerIndex(idx);
    if (i < 0) return at(0).confidence;
    if (i == count - 1) return at(i).confidence;
    const PitchEstimate& a = at(i);
    const PitchEstimate& b = at(i + 1);
    const double span = static_cast<double>(b.center - a.center);
    const double t = span > 0 ? (idx - a.center) / span : 0.0;
    return static_cast<float>(a.confidence + (b.confidence - a.confidence) * t);
}

bool PitchTrack::voicedAt(int64_t idx) const {
    if (count == 0) return false;
    const int i = lowerIndex(idx);
    if (i < 0) return at(0).voiced;
    if (i == count - 1) return at(i).voiced;
    const PitchEstimate& a = at(i);
    const PitchEstimate& b = at(i + 1);
    return (idx - a.center) <= (b.center - idx) ? a.voiced : b.voiced;
}

} // namespace perde
