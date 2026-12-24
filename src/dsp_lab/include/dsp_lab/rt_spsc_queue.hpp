#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace dsp_lab::rt {

// A single producer owns writes and a single consumer owns reads. Both actors
// must be quiescent before destruction. See docs/RUNTIME_DSP.md for ownership.
template <typename T, std::size_t Capacity>
class SpscQueue final {
    static_assert(Capacity != 0 && (Capacity & (Capacity - 1)) == 0,
                  "SpscQueue capacity must be a nonzero power of two");
    static_assert(std::is_trivially_copyable_v<T>,
                  "SpscQueue requires a trivially copyable payload");
    static_assert(std::atomic<std::size_t>::is_always_lock_free,
                  "SpscQueue requires always-lock-free cursor atomics");

public:
    // Producer only. The consumer cannot see the returned slot until publish.
    T* tryReserve() noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        const auto read = read_.load(std::memory_order_acquire);
        if (static_cast<std::size_t>(write - read) == Capacity)
            return nullptr;
        return &slots_[write & (Capacity - 1)];
    }

    // Producer only, after writing the slot returned by a successful reserve.
    void publish() noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        write_.store(write + 1, std::memory_order_release);
    }

    // Consumer only. The producer cannot reuse the slot until consume.
    const T* tryPeek() noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        if (read == write_.load(std::memory_order_acquire))
            return nullptr;
        return &slots_[read & (Capacity - 1)];
    }

    // Consumer only, after reading the slot returned by a successful peek.
    void consume() noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        read_.store(read + 1, std::memory_order_release);
    }

private:
    // Split the independently written cursors to reduce cache-line contention.
    // Unsigned cursor arithmetic continues through wraparound. The power-of-two
    // slot count ensures the wrapped cursor still selects the same slot.
    alignas(64) std::atomic<std::size_t> write_{0};
    alignas(64) std::atomic<std::size_t> read_{0};
    alignas(64) std::array<T, Capacity> slots_{};
};

} // namespace dsp_lab::rt
