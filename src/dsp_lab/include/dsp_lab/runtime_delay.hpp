// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
namespace dsp_lab::runtime {
enum class DelayReset { physical, logical };
namespace delay_detail {
template<DelayReset Policy> struct ResetState {};
template<> struct ResetState<DelayReset::logical> { std::size_t initialized = 0; };
}
// Owning fractional delay. Only prepare allocates. Delays use samples and
// clamp to [1, capacity-2]; nonfinite requests read one sample ago.
// read precedes write for a one-sample minimum delay; reset clears all state.
// Separate instances are required per independent signal/channel.
// T owns coordinates, interpolation and the write floor. Storage owns only
// retained sample precision; an explicit narrower Storage is a lossy policy.
template <class T = double, class Storage = T, DelayReset Reset = DelayReset::physical>
class DelayLine : private delay_detail::ResetState<Reset> {
  public:
    // zeroBelow is a nonnegative write-side magnitude floor; zero disables it.
    explicit DelayLine(T zeroBelow = T(1e-20)) : zeroBelow_(zeroBelow) {}
    // Setup only: allocation can throw; clears state/cursor after successful assign.
    void prepare(std::size_t capacity) {
        samples_.assign(std::max<std::size_t>(capacity, 4), Storage(0));
        position_ = 0;
        if constexpr(Reset == DelayReset::logical) this->initialized = samples_.size();
    }
    // No allocation; retain capacity and the write-side floor. Logical reset
    // is O(1): stale storage is masked until the new sequential writes cover it.
    void reset() {
        if constexpr(Reset == DelayReset::physical)
            std::fill(samples_.begin(), samples_.end(), Storage(0));
        else this->initialized = 0;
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
        const auto first = static_cast<std::size_t>(position),
                   second = (first + 1) % samples_.size();
        if constexpr(Reset == DelayReset::logical) {
            if (this->initialized != samples_.size()) {
                const T a = first < this->initialized ? static_cast<T>(samples_[first]) : T(0);
                const T b = second < this->initialized ? static_cast<T>(samples_[second]) : T(0);
                return a + (position - static_cast<T>(first)) * (b - a);
            }
        }
        return static_cast<T>(samples_[first]) +
               (position - static_cast<T>(first)) *
                   (static_cast<T>(samples_[second]) - static_cast<T>(samples_[first]));
    }
    // Write at the current cursor, then advance modulo capacity.
    void write(T sample) noexcept {
        if (samples_.empty())
            return;
        samples_[position_] = static_cast<Storage>(std::abs(sample) < zeroBelow_ ? T(0) : sample);
        if constexpr(Reset == DelayReset::logical)
            if (this->initialized < samples_.size()) ++this->initialized;
        if (++position_ == samples_.size())
            position_ = 0;
    }

  private:
    std::vector<Storage> samples_;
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
