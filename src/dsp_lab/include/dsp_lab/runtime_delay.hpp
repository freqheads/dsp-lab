// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>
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
        const auto first = static_cast<std::size_t>(position);
        const auto second = first + 1 == samples_.size() ? std::size_t(0) : first + 1;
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
    // Explicit arithmetic type for storage-independent interpolation. Setup and
    // ownership remain DelayLine's; this does not change read(T)'s body/default.
    template<class Arithmetic>
    Arithmetic readWithArithmetic(Arithmetic delaySamples) const noexcept {
        static_assert(std::is_floating_point_v<Arithmetic>, "Floating arithmetic required");
        if (samples_.empty()) return Arithmetic(0);
        const Arithmetic delay=std::isfinite(delaySamples)
            ?std::clamp(delaySamples,Arithmetic(1),static_cast<Arithmetic>(samples_.size()-2))
            :Arithmetic(1);
        Arithmetic position=static_cast<Arithmetic>(position_)-delay;
        if(position<Arithmetic(0))position+=static_cast<Arithmetic>(samples_.size());
        if(position>=static_cast<Arithmetic>(samples_.size()))position=Arithmetic(0);
        const auto first=static_cast<std::size_t>(position);
        const auto second=first+1==samples_.size()?std::size_t(0):first+1;
        const auto initialized=initializedSamples();
        const Arithmetic a=first<initialized?static_cast<Arithmetic>(samples_[first]):Arithmetic(0);
        const Arithmetic b=second<initialized?static_cast<Arithmetic>(samples_[second]):Arithmetic(0);
        return a+(position-static_cast<Arithmetic>(first))*(b-a);
    }
    // Borrowed, forward-in-age integer window. No history mutation may occur
    // until consumption finishes; invalid/exhausted cursors preserve output.
    class IntegralWindow {
      public:
        bool readNext(T& output) noexcept {
            if (!remaining_) return false;
            const auto second = index_ + 1 == capacity_ ? std::size_t(0) : index_ + 1;
            const T a=index_<initialized_?static_cast<T>(samples_[index_]):T(0);
            const T b=second<initialized_?static_cast<T>(samples_[second]):T(0);
            output = a + fraction_ * (b - a);
            if (index_ == 0) index_ = capacity_ - 1; else --index_;
            --remaining_;
            return true;
        }
      private:
        friend class DelayLine;
        const Storage* samples_ = nullptr;
        std::size_t capacity_ = 0, index_ = 0, remaining_ = 0, initialized_ = 0;
        T fraction_ = T(0);
    };
    // A span stores ascending-address samples. Consume data[size-1] down to
    // data[0] to advance in age. These are raw stored samples, not read()'s
    // zero-fraction interpolation: signed-zero/nonfinite semantics can differ.
    struct ReverseSpan {
        const Storage* data = nullptr;
        std::size_t size = 0;
    };
    class RawIntegralWindow {
      public:
        // At most two spans; invalid/exhausted reads preserve output.
        bool readNextSpan(ReverseSpan& output) noexcept {
            if (first_.size == 0) return false;
            output = first_;
            first_ = second_;
            second_ = {};
            return true;
        }
      private:
        friend class DelayLine;
        ReverseSpan first_, second_;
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
        next.samples_ = samples_.data(); next.capacity_ = capacity; next.initialized_=initializedSamples();
        next.index_ = static_cast<std::size_t>(position); next.remaining_ = count;
        next.fraction_ = position - static_cast<T>(next.index_);
        output = next;
        return true;
    }
    // Geometry is checked with exactly integralWindow's domain/precision
    // policy. This does NOT check sample finiteness or promise read() parity.
    // Logical-reset owners reject raw spans until all storage is initialized.
    // The caller owns the arithmetic/nonfinite/signed-zero policy. Borrowing
    // and invalidation rules are the same as for IntegralWindow.
    bool rawIntegralWindow(std::size_t firstAge, std::size_t count,
                           RawIntegralWindow& output) const noexcept {
        if (initializedSamples()!=samples_.size()) return false;
        IntegralWindow checked;
        if (!integralWindow(firstAge, count, checked)) return false;
        const auto firstCount = std::min(count, checked.index_ + 1);
        RawIntegralWindow next;
        next.first_ = {samples_.data() + checked.index_ + 1 - firstCount, firstCount};
        const auto secondCount = count - firstCount;
        if (secondCount != 0)
            next.second_ = {samples_.data() + samples_.size() - secondCount, secondCount};
        output = next;
        return true;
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
    std::size_t initializedSamples() const noexcept {
        if constexpr(Reset==DelayReset::logical) return this->initialized;
        return samples_.size();
    }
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
