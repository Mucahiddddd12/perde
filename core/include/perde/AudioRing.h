#pragma once
// Absolute-indexed single-channel sample history (power-of-two ring).
#include <cstdint>
#include <vector>

namespace perde {

class AudioRing {
public:
    /** Allocates at least `capacity` samples. Not real-time safe. */
    void prepare(int capacity) {
        size_t c = 1;
        while (c < static_cast<size_t>(capacity < 1 ? 1 : capacity)) c <<= 1;
        buf.assign(c, 0.0f);
        mask = static_cast<int64_t>(c) - 1;
        reset(0);
    }
    /** Clears history; the next pushed sample gets index `start`. */
    void reset(int64_t start = 0) {
        std::fill(buf.begin(), buf.end(), 0.0f);
        endIdx = start;
        startIdx = start;
    }
    void push(const float* x, int n) {
        for (int i = 0; i < n; ++i) buf[static_cast<size_t>((endIdx + i) & mask)] = x[i];
        endIdx += n;
    }
    void push(float x) { buf[static_cast<size_t>(endIdx & mask)] = x; ++endIdx; }
    /** One past the newest sample. */
    int64_t end() const { return endIdx; }
    /** Oldest sample still held. */
    int64_t begin() const {
        const int64_t b = endIdx - static_cast<int64_t>(buf.size());
        return b > startIdx ? b : startIdx;
    }
    int capacity() const { return static_cast<int>(buf.size()); }
    /** Sample at absolute index; 0 outside [begin(), end()). */
    float at(int64_t idx) const {
        if (idx < begin() || idx >= endIdx) return 0.0f;
        return buf[static_cast<size_t>(idx & mask)];
    }
    /** Unchecked access for hot loops (caller guarantees range). */
    float atUnchecked(int64_t idx) const { return buf[static_cast<size_t>(idx & mask)]; }

private:
    std::vector<float> buf{0.0f};
    int64_t mask = 0;
    int64_t endIdx = 0, startIdx = 0;
};

} // namespace perde
