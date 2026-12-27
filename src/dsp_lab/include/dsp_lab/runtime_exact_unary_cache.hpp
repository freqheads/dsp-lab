// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>
#include <utility>

namespace dsp_lab::runtime {
// Exact finite VALUE memoization, not a replacement for function side effects.
// Dedicate each instance to one pure unary function/context and stable FP mode;
// reset on prepare/reset/context/environment change. Serialize access. The
// caller's noexcept function must itself be safe for the processing thread.
// No allocation, locks, I/O, queue or environment mutation occurs in the cache.
template<class Float> class ExactUnaryCache {
    static_assert(std::is_same_v<Float, float> || std::is_same_v<Float, double>,
                  "ExactUnaryCache requires native float or double");
    using Bits = std::conditional_t<std::is_same_v<Float, float>, std::uint32_t, std::uint64_t>;
    static_assert(sizeof(Float) == sizeof(Bits) && std::numeric_limits<Float>::is_iec559 &&
                  std::numeric_limits<Float>::radix == 2 &&
                  std::numeric_limits<Float>::digits == (std::is_same_v<Float,float> ? 24 : 53) &&
                  std::numeric_limits<Float>::max_exponent == (std::is_same_v<Float,float> ? 128 : 1024),
                  "ExactUnaryCache requires IEEE binary32/binary64 without padding");
    static constexpr Bits exponentMask = std::is_same_v<Float,float>
        ? Bits(0x7f800000u) : Bits(0x7ff0000000000000ull);
    static Bits encode(Float value) noexcept {
        Bits bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }
    static Float decode(Bits bits) noexcept {
        Float value;
        std::memcpy(&value, &bits, sizeof(value));
        return value;
    }
    static bool finite(Bits bits) noexcept { return (bits & exponentMask) != exponentMask; }
public:
    ExactUnaryCache() noexcept = default;
    // Copies retain the entry; the same function/context/FP contract still applies.
    bool hasValue() const noexcept { return valid_; }
    void reset() noexcept { valid_ = false; key_ = Bits(0); result_ = Bits(0); }
    void invalidate() noexcept { reset(); }

    template<class Unary> Float evaluate(Float input, Unary&& unary) noexcept {
        static_assert(std::is_same_v<decltype(std::forward<Unary>(unary)(input)), Float>,
                      "ExactUnaryCache callable must return exactly Float by value");
        static_assert(noexcept(std::forward<Unary>(unary)(input)),
                      "ExactUnaryCache callable must be noexcept");
        const Bits key = encode(input); // integer classification: no sNaN FP comparison
        const bool finiteInput = finite(key);
        if (finiteInput && valid_ && key_ == key) return decode(result_);
        // Nonfinites and every miss discard the prior entry before the callback.
        invalidate();
        const Float value = std::forward<Unary>(unary)(input);
        const Bits result = encode(value);
        if (finiteInput && finite(result)) {
            key_ = key;
            result_ = result;
            valid_ = true;
        }
        return value;
    }
private:
    Bits key_ = Bits(0), result_ = Bits(0);
    bool valid_ = false;
};
} // namespace dsp_lab::runtime
