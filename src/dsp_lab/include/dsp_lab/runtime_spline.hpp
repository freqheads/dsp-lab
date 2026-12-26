// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cfenv>
#include <cstring>
#include <limits>
#include <cstddef>
#include <type_traits>

namespace dsp_lab::runtime {

// Optional immutable caller-owned Thomas factors. Prepare outside processing.
// PrefixCapacity bounds SETUP storage/search, not supported knot count. Setup
// succeeds only after the complete native-Float recurrence is bitwise stationary.
// Then every later index reuses the identical factor, with no approximate cutoff.
// Caller promises FE_TONEAREST throughout use, native Float precision and matching
// compiler/contraction/denormal policy. ready() checks setup, not current state.
// Setup may raise FE_INEXACT; optional preparation omits factor divisions and
// need not reproduce their flags or trap timing. Use ordinary prepare() when
// those side effects are part of the contract. No hot fenv queries or allocation.
template<std::size_t Capacity, typename Float> class UniformNaturalCubicSpline;

template<std::size_t PrefixCapacity = 16, typename Float = double>
class UniformNaturalCubicSplineCompactRneFactors {
    static_assert(PrefixCapacity >= 2, "Need room to verify stationary factors");
    static_assert(std::numeric_limits<Float>::is_iec559 &&
                  std::numeric_limits<Float>::radix == 2 &&
                  (std::numeric_limits<Float>::digits == 24 ||
                   std::numeric_limits<Float>::digits == 53),
                  "Compact RNE factors require IEEE binary32 or binary64");
  public:
    struct RoundToNearestLifetime {};
    explicit UniformNaturalCubicSplineCompactRneFactors(RoundToNearestLifetime) noexcept
        : data_(makeData()) {}
    bool ready() const noexcept { return data_.ready; }
    std::size_t tailIndex() const noexcept { return data_.tailIndex; }
    static constexpr std::size_t prefixCapacity() noexcept { return PrefixCapacity; }
    // Factor indices start at one. Any positive index is covered when ready.
    // Failed reads preserve all three output arguments.
    bool factor(std::size_t index, Float& denominator, Float& sixOverDenominator,
                Float& reciprocal) const noexcept {
        if (!ready() || index == 0) return false;
        const auto& f = at(index);
        denominator = f.denominator; sixOverDenominator = f.sixOverDenominator;
        reciprocal = f.reciprocal;
        return true;
    }
  private:
    template<std::size_t, typename> friend class UniformNaturalCubicSpline;
    struct Factor { Float denominator = 0, sixOverDenominator = 0, reciprocal = 0; };
    struct Data {
        std::array<Factor, PrefixCapacity> prefix{};
        std::size_t tailIndex = 0;
        bool ready = false;
    };
    static bool sameBits(Float a, Float b) noexcept {
        return std::memcmp(&a, &b, sizeof(Float)) == 0;
    }
    static bool sameBits(const Factor& a, const Factor& b) noexcept {
        return sameBits(a.denominator, b.denominator) &&
               sameBits(a.sixOverDenominator, b.sixOverDenominator) &&
               sameBits(a.reciprocal, b.reciprocal);
    }
    static Data makeData() noexcept {
        Data data;
        if (std::fegetround() != FE_TONEAREST) return data;
        Float previousReciprocal = Float(0);
        for (std::size_t i = 1; i <= PrefixCapacity; ++i) {
            auto& f = data.prefix[i - 1];
            f.denominator = Float(4) - previousReciprocal;
            f.sixOverDenominator = Float(6) / f.denominator;
            f.reciprocal = Float(1) / f.denominator;
            if (i > 1 && sameBits(f.reciprocal, previousReciprocal) &&
                sameBits(f, data.prefix[i - 2])) {
                data.tailIndex = i - 1;
                data.ready = true;
                return data;
            }
            previousReciprocal = f.reciprocal;
        }
        return data;
    }
    const Factor& at(std::size_t index) const noexcept {
        return data_.prefix[std::min(index, data_.tailIndex) - 1];
    }
    const Data data_;
};

// Uniform-grid natural cubic interpolation with bounded, instance-owned
// storage. Coordinates are origin+i*spacing; value/coordinate units belong to
// the caller. No amplitude constraint, extrapolation, normalization, window,
// history, audio queue, allocation, I/O, or synchronization is implicit.
//
// prepare() is O(count), evaluate() is O(1), reset() is O(1). All three arrays
// have Capacity entries. Ordinary Float arithmetic follows the consumer's
// compiler/contraction/denormal settings. Second derivatives are stored in
// normalized knot coordinates, avoiding an implicit spacing-squared overflow.
// Finite inputs whose intermediate arithmetic overflows may be rejected.
//
// IMPORTANT: EVERY prepare attempt first invalidates the previous model.
// Failure leaves size()==0 and evaluate() unavailable, never a partially live
// spline. To retain a previously audible spline, prepare an inactive instance
// and publish it only after success. Calls on one instance must be serialized.
template<std::size_t Capacity, typename Float = double>
class UniformNaturalCubicSpline {
    static_assert(Capacity >= 2, "A spline requires at least two knots");
    static_assert(std::is_floating_point<Float>::value, "Float must be floating point");
  public:
    // Copy finite values from a valid count-element caller-owned span. Require
    // 2<=count<=Capacity, finite origin, finite positive spacing, a finite span
    // and strictly increasing representable knot coordinates. Natural endpoint
    // second derivatives are zero. No pointer to caller storage is retained.
    bool prepare(const Float* values, std::size_t count,
                 Float origin = Float(0), Float spacing = Float(1)) noexcept {
        reset();
        if (!values || count < 2 || count > Capacity || !std::isfinite(origin) ||
            !std::isfinite(spacing) || !(spacing > Float(0))) return false;
        const Float span = Float(count - 1) * spacing;
        const Float endpoint = origin + span;
        if (!std::isfinite(span) || !std::isfinite(endpoint) || !(endpoint > origin))
            return false;
        Float previousCoordinate = origin;
        for (std::size_t i = 0; i < count; ++i) {
            if (!std::isfinite(values[i])) return false;
            if (i) {
                const Float coordinate = origin + Float(i) * spacing;
                if (!std::isfinite(coordinate) || !(coordinate > previousCoordinate))
                    return false;
                previousCoordinate = coordinate;
            }
            values_[i] = values[i];
        }
        second_[0] = second_[count - 1] = Float(0);
        reciprocal_[0] = Float(0);
        // Thomas elimination for m[i-1]+4*m[i]+m[i+1]=6*delta^2(y[i]).
        // m is the second derivative in NORMALIZED, unit-spaced coordinates.
        for (std::size_t i = 1; i + 1 < count; ++i) {
            const Float denominator = Float(4) - reciprocal_[i - 1];
            const Float delta = (values_[i + 1] - values_[i]) -
                                (values_[i] - values_[i - 1]);
            const Float next = (Float(6) / denominator) * delta -
                               second_[i - 1] / denominator;
            if (!std::isfinite(next)) return false;
            reciprocal_[i] = Float(1) / denominator;
            second_[i] = next;
        }
        for (std::size_t i = count - 2; i > 0; --i) {
            second_[i] -= reciprocal_[i] * second_[i + 1];
            if (!std::isfinite(second_[i])) return false;
        }
        count_ = count; origin_ = origin; spacing_ = spacing; endpoint_ = endpoint;
        return true;
    }


    // Opt-in compact exact index factors; the ordinary API/storage is unchanged.
    // No owner pointer survives preparation. The owner must have reached its
    // verified stationary tail; too-small PrefixCapacity returns not-ready.
    // Caller provides the RNE-lifetime/precision/compiler policy promised by it.
    // Literal value-dependent division and value arithmetic remain unchanged.
    template<std::size_t PrefixCapacity>
    bool prepareWithCompactRneFactors(
            const UniformNaturalCubicSplineCompactRneFactors<PrefixCapacity, Float>& factors,
            const Float* values, std::size_t count,
            Float origin = Float(0), Float spacing = Float(1)) noexcept {
        reset();
        if (!factors.ready() ||
            !values || count < 2 || count > Capacity || !std::isfinite(origin) ||
            !std::isfinite(spacing) || !(spacing > Float(0))) return false;
        const Float span = Float(count - 1) * spacing;
        const Float endpoint = origin + span;
        if (!std::isfinite(span) || !std::isfinite(endpoint) || !(endpoint > origin))
            return false;
        Float previousCoordinate = origin;
        for (std::size_t i = 0; i < count; ++i) {
            if (!std::isfinite(values[i])) return false;
            if (i) {
                const Float coordinate = origin + Float(i) * spacing;
                if (!std::isfinite(coordinate) || !(coordinate > previousCoordinate))
                    return false;
                previousCoordinate = coordinate;
            }
            values_[i] = values[i];
        }
        second_[0] = second_[count - 1] = Float(0);
        reciprocal_[0] = Float(0);
        for (std::size_t i = 1; i + 1 < count; ++i) {
            const auto& factor = factors.at(i);
            const Float denominator = factor.denominator;
            const Float delta = (values_[i + 1] - values_[i]) -
                                (values_[i] - values_[i - 1]);
            const Float next = factor.sixOverDenominator * delta -
                               second_[i - 1] / denominator;
            if (!std::isfinite(next)) return false;
            reciprocal_[i] = factor.reciprocal;
            second_[i] = next;
        }
        for (std::size_t i = count - 2; i > 0; --i) {
            second_[i] -= reciprocal_[i] * second_[i + 1];
            if (!std::isfinite(second_[i])) return false;
        }
        count_ = count; origin_ = origin; spacing_ = spacing; endpoint_ = endpoint;
        return true;
    }

    // Evaluate inside the inclusive prepared coordinate domain. derivative=0
    // returns a value; 1/2 return first/second physical-coordinate derivatives.
    // Other orders, nonfinite/out-of-domain x, invalid preparation, or nonfinite
    // arithmetic return false and preserve output. No extrapolation or clamp of
    // a caller's out-of-domain coordinate occurs. Exact representable knot
    // queries return the copied knot value without interpolation arithmetic.
    bool evaluate(Float x, Float& output, unsigned derivative = 0) const noexcept {
        if (!valid() || derivative > 2 || !std::isfinite(x) || x < origin_ || x > endpoint_)
            return false;
        const Float position = (x - origin_) / spacing_;
        if (!std::isfinite(position)) return false;
        const std::size_t last = count_ - 1;
        const Float nearest = std::floor(position + Float(.5));
        if (derivative == 0 && nearest >= Float(0) && nearest <= Float(last)) {
            const auto knot = static_cast<std::size_t>(nearest);
            if (x == origin_ + Float(knot) * spacing_) { output = values_[knot]; return true; }
        }
        // An inclusive endpoint may divide a few ulps above its ideal integer;
        // it still belongs to the final interval, never outside caller storage.
        const std::size_t index = position >= Float(last)
            ? last - 1 : static_cast<std::size_t>(std::floor(position));
        const Float t = x == endpoint_ ? Float(1) : position - Float(index);
        const Float a = Float(1) - t, b = t;
        Float value;
        if (derivative == 0) {
            value = a * values_[index] + b * values_[index + 1] +
                ((a * a * a - a) * second_[index] +
                 (b * b * b - b) * second_[index + 1]) / Float(6);
        } else if (derivative == 1) {
            value = ((values_[index + 1] - values_[index]) +
                ((Float(1) - Float(3) * a * a) * second_[index] +
                 (Float(3) * b * b - Float(1)) * second_[index + 1]) / Float(6)) / spacing_;
        } else {
            value = ((a * second_[index] + b * second_[index + 1]) / spacing_) / spacing_;
        }
        if (!std::isfinite(value)) return false;
        output = value;
        return true;
    }

    void reset() noexcept { count_ = 0; origin_ = endpoint_ = Float(0); spacing_ = Float(1); }
    bool valid() const noexcept { return count_ >= 2; }
    std::size_t size() const noexcept { return count_; }
    Float origin() const noexcept { return origin_; }
    Float spacing() const noexcept { return spacing_; }
    Float end() const noexcept { return endpoint_; }
  private:
    std::array<Float, Capacity> values_{}, second_{}, reciprocal_{};
    std::size_t count_ = 0;
    Float origin_ = 0, spacing_ = 1, endpoint_ = 0;
};

} // namespace dsp_lab::runtime
