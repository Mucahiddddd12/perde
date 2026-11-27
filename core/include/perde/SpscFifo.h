#pragma once
// Lock-free single-producer / single-consumer FIFO (audio thread -> GUI thread).
#include <atomic>
#include <cstddef>

namespace perde {

template <typename T, int N>
class SpscFifo {
    static_assert(N >= 2 && (N & (N - 1)) == 0, "N must be a power of two");

public:
    /** Producer side. Returns false (drops the item) when full; never blocks. */
    bool push(const T& v) {
        const size_t w = writeIdx.load(std::memory_order_relaxed);
        if (w - readIdx.load(std::memory_order_acquire) >= static_cast<size_t>(N)) return false;
        items[w & static_cast<size_t>(N - 1)] = v;
        writeIdx.store(w + 1, std::memory_order_release);
        return true;
    }
    /** Consumer side. Returns false when empty. */
    bool pop(T& v) {
        const size_t r = readIdx.load(std::memory_order_relaxed);
        if (r == writeIdx.load(std::memory_order_acquire)) return false;
        v = items[r & static_cast<size_t>(N - 1)];
        readIdx.store(r + 1, std::memory_order_release);
        return true;
    }

private:
    T items[N]{};
    std::atomic<size_t> writeIdx{0}, readIdx{0};
};

} // namespace perde
