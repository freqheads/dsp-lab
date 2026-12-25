#pragma once

#include <algorithm>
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
        std::size_t count;
        return tryReserve(count);
    }

    // Producer only. Report contiguous capacity from the write cursor.
    // A full queue returns nullptr and sets count to zero.
    T* tryReserve(std::size_t& count) noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        const auto read = read_.load(std::memory_order_acquire);
        const auto offset = write & (Capacity - 1);
        count = std::min(Capacity - (write - read), Capacity - offset);
        return count ? &slots_[offset] : nullptr;
    }

    // Producer only, after writing the slot returned by a successful reserve.
    void publish() noexcept {
        publish(1);
    }

    // Producer only. Publish an initialized prefix of the reserved span.
    void publish(std::size_t count) noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        write_.store(write + count, std::memory_order_release);
    }

    // Consumer only. The producer cannot reuse the slot until consume.
    const T* tryPeek() noexcept {
        std::size_t count;
        return tryPeek(count);
    }

    // Consumer only. Report contiguous readable items from the read cursor.
    // An empty queue returns nullptr and sets count to zero.
    const T* tryPeek(std::size_t& count) noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        const auto write = write_.load(std::memory_order_acquire);
        const auto offset = read & (Capacity - 1);
        count = std::min(write - read, Capacity - offset);
        return count ? &slots_[offset] : nullptr;
    }

    // Consumer only, after reading the slot returned by a successful peek.
    void consume() noexcept {
        consume(1);
    }

    // Consumer only. Release a prefix of the peeked span.
    void consume(std::size_t count) noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        read_.store(read + count, std::memory_order_release);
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
