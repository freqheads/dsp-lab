// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <type_traits>

namespace dsp_lab::runtime {

// Single-owner, bounded FIFO. No allocation, synchronization, wait policy,
// clock or implicit overflow latch. Payloads are copied without conversion.
template<class T, std::size_t Capacity>
class FixedFifo final {
    static_assert(Capacity > 0, "A FIFO needs positive capacity");
    static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_copy_assignable_v<T> &&
                  std::is_trivially_default_constructible_v<T>,
                  "FIFO payloads must have trivial storage and copy semantics");
public:
    static constexpr std::size_t capacity() noexcept { return Capacity; }
    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    bool full() const noexcept { return size_ == Capacity; }

    // Full: reject newest, preserving the queue. Caller owns overflow policy.
    bool push(const T& value) noexcept {
        if (full()) return false;
        values_[write_] = value;
        write_ = next(write_);
        ++size_;
        return true;
    }
    // Empty: preserve queue and output; never synthesize a payload.
    bool pop(T& output) noexcept {
        if (empty()) return false;
        output = values_[read_];
        read_ = next(read_);
        --size_;
        return true;
    }
    bool peek(T& output) const noexcept {
        if (empty()) return false;
        output = values_[read_];
        return true;
    }
    // Overwrite the current oldest payload only. Empty: preserve all state.
    // Occupancy and read/write cursors remain unchanged on success as well.
    bool replaceFront(const T& value) noexcept {
        if (empty()) return false;
        values_[read_] = value;
        return true;
    }
    // Logical reset; retired storage is not scrubbed.
    void clear() noexcept { read_ = write_ = size_ = 0; }

    // Replace from actual oldest-first payloads. Null is allowed only for an
    // empty snapshot. Invalid shape preserves state; readable range is the
    // caller's responsibility. Default construction is an empty queue only,
    // not an assertion about any device's actual startup history.
    bool prepare(const T* oldestFirst, std::size_t count) noexcept {
        if (count > Capacity || (count && !oldestFirst)) return false;
        clear();
        for (std::size_t i = 0; i < count; ++i) push(oldestFirst[i]);
        return true;
    }
private:
    static constexpr std::size_t next(std::size_t index) noexcept {
        return index == Capacity - 1 ? 0 : index + 1;
    }
    std::array<T, Capacity> values_{};
    std::size_t read_ = 0, write_ = 0, size_ = 0;
};

} // namespace dsp_lab::runtime
