// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_delay.hpp>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>
#include <vector>

namespace dsp_lab::runtime {
// Optional serial-access adapter. Sample storage/arithmetic remain DelayLine's.
// Stable address required: copying/moving could invalidate a live read borrow.
// Epoch is configurable only to make exhaustion practical to exercise in tests.
template<class T = double, class Epoch = std::uint64_t>
class CertifiedDelayHistory {
    static_assert(std::is_floating_point_v<T>, "Floating-point samples required");
    static_assert(std::numeric_limits<T>::is_iec559 && (sizeof(T) == 4 || sizeof(T) == 8),
                  "IEEE binary32 or binary64 samples required");
    static_assert(std::is_nothrow_move_assignable_v<DelayLine<T>>,
                  "Transactional prepare requires no-throw storage transfer");
    static_assert(std::is_integral_v<Epoch> && std::is_unsigned_v<Epoch> &&
                  !std::is_same_v<Epoch, bool>, "Unsigned epoch required");
  public:
    CertifiedDelayHistory() = default;
    CertifiedDelayHistory(const CertifiedDelayHistory&) = delete;
    CertifiedDelayHistory& operator=(const CertifiedDelayHistory&) = delete;
    CertifiedDelayHistory(CertifiedDelayHistory&&) = delete;
    CertifiedDelayHistory& operator=(CertifiedDelayHistory&&) = delete;

    class ReadBorrow {
      public:
        ReadBorrow() = default;
        ReadBorrow(const ReadBorrow&) = delete;
        ReadBorrow& operator=(const ReadBorrow&) = delete;
        ReadBorrow(ReadBorrow&&) = delete;
        ReadBorrow& operator=(ReadBorrow&&) = delete;
        ~ReadBorrow() { release(); }
        void release() noexcept {
            if (owner_) { --owner_->borrows_; owner_ = nullptr; }
        }
        bool valid() const noexcept {
            return owner_ && owner_->epoch_ == epoch_ &&
                owner_->capacity() == capacity_ && owner_->borrows_ != 0;
        }
        bool certified() const noexcept { return valid() && owner_->unsafeCount_ == 0; }
        T maximumMagnitude() const noexcept { return valid() ? owner_->bound_ : T(0); }
        std::size_t capacity() const noexcept { return valid() ? capacity_ : 0; }
        const DelayLine<T>* underlying() const noexcept {
            return valid() ? &owner_->history_ : nullptr;
        }
        class RawWindow {
          public:
            // The originating borrow must stay alive at its stable address.
            // Invalid/released/exhausted windows preserve the output span.
            bool readNextSpan(typename DelayLine<T>::ReverseSpan& output) noexcept {
                return borrow_ && borrow_->generation_ == generation_ &&
                    borrow_->valid() && raw_.readNextSpan(output);
            }
          private:
            friend class ReadBorrow;
            const ReadBorrow* borrow_ = nullptr;
            Epoch generation_ = 0;
            typename DelayLine<T>::RawIntegralWindow raw_;
        };
        bool rawIntegralWindow(std::size_t firstAge, std::size_t count,
                               RawWindow& output) const noexcept {
            if (!valid()) return false;
            RawWindow next;
            if (!owner_->history_.rawIntegralWindow(firstAge, count, next.raw_)) return false;
            next.borrow_ = this;
            next.generation_ = generation_;
            output = next;
            return true;
        }
      private:
        friend class CertifiedDelayHistory;
        const CertifiedDelayHistory* owner_ = nullptr;
        Epoch epoch_ = 0;
        Epoch generation_ = 0;
        std::size_t capacity_ = 0;
    };

    // Setup only. Invalid arguments/busy/exhausted epochs return false; allocation
    // failures throw. Either failure leaves the complete previous state intact.
    bool prepare(std::size_t requestedCapacity, T maximumMagnitude) {
        const auto capacity = std::max<std::size_t>(requestedCapacity, 4);
        if (!canMutate() || !std::isnormal(maximumMagnitude) ||
            maximumMagnitude <= T(0) || maximumMagnitude > std::numeric_limits<T>::max() / T(2) ||
            static_cast<long double>(capacity) > std::ldexp(1.L, std::numeric_limits<T>::digits))
            return false;
        std::vector<unsigned char> nextUnsafe(capacity, 0);
        DelayLine<T> nextHistory(T(0));
        nextHistory.prepare(capacity);
        history_ = std::move(nextHistory);
        unsafe_.swap(nextUnsafe);
        position_ = 0; unsafeCount_ = 0; bound_ = maximumMagnitude;
        boundBits_ = magnitudeBits(maximumMagnitude);
        ++epoch_;
        discontinuityEpoch_=epoch_;
        return true;
    }
    // Exact zero reset values are certified; final-zero read results still
    // restart through the existing checked reader. No allocation.
    bool reset() noexcept {
        if (!prepared() || !canMutate()) return false;
        history_.reset();
        std::fill(unsafe_.begin(), unsafe_.end(), 0);
        position_ = 0; unsafeCount_ = 0;
        ++epoch_;
        discontinuityEpoch_=epoch_;
        return true;
    }
    // Never clamp/sanitize rejected values: write every bit as DelayLine(0)
    // would, update exactly the overwritten slot, then advance both cursors.
    bool write(T sample) noexcept {
        if (!prepared() || !canMutate()) return false;
        const auto bits = magnitudeBits(sample);
        // Integer classification is unaffected by FTZ/DAZ. Both exact zero
        // signs are accepted; every nonzero subnormal is rejected unchanged.
        const unsigned char unsafe = !(bits == 0 || (bits >= minimumNormalBits && bits <= boundBits_));
        unsafeCount_ -= unsafe_[position_];
        unsafeCount_ += unsafe;
        unsafe_[position_] = unsafe;
        history_.write(sample);
        if (++position_ == capacity()) position_ = 0;
        ++epoch_;
        return true;
    }
    // Serialized access only; this counter is deliberately not a thread lock.
    // Writes/reset/prepare refuse while any const borrow exists, including an
    // uncertified borrow. Duplicate concurrent const borrows are permitted.
    bool borrow(ReadBorrow& output) const noexcept {
        if (!prepared() || output.owner_ || output.generation_ == std::numeric_limits<Epoch>::max() ||
            borrows_ == std::numeric_limits<std::size_t>::max())
            return false;
        ++output.generation_;
        output.owner_ = this; output.epoch_ = epoch_; output.capacity_ = capacity();
        ++borrows_;
        return true;
    }
    bool prepared() const noexcept { return !unsafe_.empty(); }
    bool certified() const noexcept { return prepared() && unsafeCount_ == 0; }
    std::size_t capacity() const noexcept { return history_.capacity(); }
    std::size_t unsafeSlotCount() const noexcept { return unsafeCount_; }
    std::size_t activeBorrows() const noexcept { return borrows_; }
    Epoch epoch() const noexcept { return epoch_; }
    // Metadata changes only at successful prepare/reset, never ordinary write.
    // It shares the nonwrapping mutation epoch and introduces no raw storage.
    Epoch discontinuityEpoch() const noexcept { return discontinuityEpoch_; }
    T maximumMagnitude() const noexcept { return bound_; }
    // Read-only legacy compatibility view; serial lifetime rules still apply.
    const DelayLine<T>& underlying() const noexcept { return history_; }
  private:
    using Bits = std::conditional_t<sizeof(T) == 8, std::uint64_t, std::uint32_t>;
    static constexpr Bits minimumNormalBits = sizeof(T) == 8 ? Bits(0x0010000000000000ULL) : Bits(0x00800000UL);
    static constexpr Bits magnitudeMask = sizeof(T) == 8 ? Bits(0x7fffffffffffffffULL) : Bits(0x7fffffffUL);
    static Bits magnitudeBits(T sample) noexcept {
        Bits bits;
        std::memcpy(&bits, &sample, sizeof(bits));
        return bits & magnitudeMask;
    }
    bool canMutate() const noexcept {
        return borrows_ == 0 && epoch_ != std::numeric_limits<Epoch>::max();
    }
    DelayLine<T> history_{T(0)};
    std::vector<unsigned char> unsafe_;
    std::size_t position_ = 0, unsafeCount_ = 0;
    mutable std::size_t borrows_ = 0;
    T bound_ = T(0);
    Bits boundBits_ = 0;
    Epoch epoch_ = 0, discontinuityEpoch_ = 0;
};
} // namespace dsp_lab::runtime
