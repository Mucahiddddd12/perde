#pragma once
// Recent pitch estimates, queryable by absolute sample index.
#include <perde/Types.h>

#include <vector>

namespace perde {

class PitchTrack {
public:
    /** Allocates room for `capacity` estimates. Not real-time safe. */
    void prepare(int capacity, double sampleRate);
    void reset();
    /** Estimates must be pushed with non-decreasing centres. */
    void push(const PitchEstimate& e);
    /** Period (samples) at idx: linear between voiced neighbours, held past either end; `fallback` if none voiced. */
    float periodAt(int64_t idx, float fallback) const;
    float confidenceAt(int64_t idx) const;
    /** Voiced flag of the estimate nearest to idx (held past the newest). */
    bool voicedAt(int64_t idx) const;
    int64_t lastCenter() const;
    int size() const { return count; }

private:
    const PitchEstimate& at(int i) const { return items[static_cast<size_t>((head + i) % cap)]; } // 0 = oldest
    int lowerIndex(int64_t idx) const; // last i with centre <= idx, or -1

    std::vector<PitchEstimate> items{1};
    int cap = 1, head = 0, count = 0;
    double sr = 48000;
};

} // namespace perde
