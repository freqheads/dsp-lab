// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <vector>
namespace dsp_lab::runtime {
// Owning fractional delay. Only prepare allocates. Delays use samples and
// clamp to [1, capacity-2]; nonfinite requests read one sample ago.
// read precedes write for a one-sample minimum delay; reset clears all state.
// Separate instances are required per independent signal/channel.
template <class T = double> class DelayLine {
  public:
    // zeroBelow is a nonnegative write-side magnitude floor; zero disables it.
    explicit DelayLine(T zeroBelow = T(1e-20)) : zeroBelow_(zeroBelow) {}
    // Setup only: allocation can throw; clears state/cursor after successful assign.
    void prepare(std::size_t capacity) {
        samples_.assign(std::max<std::size_t>(capacity, 4), T(0));
        position_ = 0;
    }
    // No allocation; retain capacity and the write-side floor.
    void reset() {
        std::fill(samples_.begin(), samples_.end(), T(0));
        position_ = 0;
    }
    // Non-destructive fractional read; independent of subsequent writes.
    T read(T delaySamples) const noexcept {
        if (samples_.empty())
            return T(0);
        const T delay = std::isfinite(delaySamples)
                            ? std::clamp(delaySamples, T(1), static_cast<T>(samples_.size() - 2))
                            : T(1);
        T position = static_cast<T>(position_) - delay;
        if (position < T(0))
            position += static_cast<T>(samples_.size());
        if (position >= static_cast<T>(samples_.size()))
            position = T(0);
        const auto first = static_cast<std::size_t>(position);
        // first is in [0, capacity); one bounded wrap avoids integer division.
        // Keep the fractional interpolation expression and its order unchanged.
        const auto second = first + 1 == samples_.size() ? std::size_t(0) : first + 1;
        return samples_[first] +
               (position - static_cast<T>(first)) * (samples_[second] - samples_[first]);
    }
    // Borrowed, forward-in-age integer window. No history mutation may occur
    // until consumption finishes; invalid/exhausted cursors preserve output.
    class IntegralWindow {
      public:
        bool readNext(T& output) noexcept {
            if (!remaining_) return false;
            const auto second = index_ + 1 == capacity_ ? std::size_t(0) : index_ + 1;
            output = samples_[index_] + fraction_ * (samples_[second] - samples_[index_]);
            if (index_ == 0) index_ = capacity_ - 1; else --index_;
            --remaining_;
            return true;
        }
      private:
        friend class DelayLine;
        const T* samples_ = nullptr;
        std::size_t capacity_ = 0, index_ = 0, remaining_ = 0;
        T fraction_ = T(0);
    };
    std::size_t capacity() const noexcept { return samples_.size(); }
    // Checked once, before any output/cursor write. Ages increase by one.
    // The capacity must be exactly representable by T; interpolation retains
    // the legacy zero-fraction arithmetic, including NaN/signed-zero behavior.
    bool integralWindow(std::size_t firstAge, std::size_t count,
                        IntegralWindow& output) const noexcept {
        static_assert(std::is_floating_point<T>::value,
                      "IntegralWindow requires a floating-point sample type");
        const auto capacity = samples_.size();
        if (capacity < 4 || count == 0 || firstAge < 1 || firstAge > capacity - 2 ||
            count - 1 > capacity - 2 - firstAge) return false;
        if constexpr (std::numeric_limits<T>::digits < std::numeric_limits<std::size_t>::digits) {
            if (capacity > (std::size_t(1) << std::numeric_limits<T>::digits)) return false;
        }
        T position = static_cast<T>(position_) - static_cast<T>(firstAge);
        if (position < T(0)) position += static_cast<T>(capacity);
        if (position >= static_cast<T>(capacity)) position = T(0);
        IntegralWindow next;
        next.samples_ = samples_.data(); next.capacity_ = capacity;
        next.index_ = static_cast<std::size_t>(position); next.remaining_ = count;
        next.fraction_ = position - static_cast<T>(next.index_);
        output = next;
        return true;
    }
    // Write at the current cursor, then advance modulo capacity.
    void write(T sample) noexcept {
        if (samples_.empty())
            return;
        samples_[position_] = std::abs(sample) < zeroBelow_ ? T(0) : sample;
        if (++position_ == samples_.size())
            position_ = 0;
    }

  private:
    std::vector<T> samples_;
    std::size_t position_ = 0;
    T zeroBelow_;
};
// Caller-owned integer delay/ring, preserving read-before-write order.
template <class Buffer, class T>
inline T exchangeDelay(Buffer &buffer, std::size_t position, T input) noexcept {
    const T delayed = buffer[position];
    buffer[position] = input;
    return delayed;
}
} // namespace dsp_lab::runtime
