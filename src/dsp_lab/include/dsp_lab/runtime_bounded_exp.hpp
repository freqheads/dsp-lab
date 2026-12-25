// SPDX-License-Identifier: MIT
// Worker066 original APIs retained; Worker099 additive normal-input proposal; unadmitted.
#pragma once
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

namespace dsp_lab::runtime::experimental {
enum class ExpReduction { nearest, floor };

namespace bounded_exp_detail {
inline std::uint64_t bits(double value) noexcept {
    std::uint64_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}
inline double fromBits(std::uint64_t value) noexcept {
    double result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

// Check before ANY floating arithmetic. Do not alter the caller's environment.
// Reject unknown platforms, non-nearest, enabled traps and flushing modes.
// Compiler flags must separately reject fast-math/reassociation/excess precision.
inline bool supportedEnvironment() noexcept {
#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
    return false;
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    std::uint64_t fpcr;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    constexpr std::uint64_t forbidden =
        (std::uint64_t(3) << 22) | // rounding; nearest is zero
        (std::uint64_t(1) << 24) | // FZ
        (std::uint64_t(1) << 19) | // FZ16 (conservatively rejected)
        (std::uint64_t(1) << 25) | // DN (conservatively rejected)
        (std::uint64_t(0x1f) << 8) | // IOE,DZE,OFE,UFE,IXE traps
        (std::uint64_t(1) << 15) | // IDE trap
        std::uint64_t(3); // AFP FIZ/AH, conservatively rejected
    return (fpcr & forbidden) == 0;
#elif defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    std::uint32_t mxcsr;
    unsigned short control;
    __asm__ __volatile__("stmxcsr %0" : "=m"(mxcsr));
    __asm__ __volatile__("fnstcw %0" : "=m"(control));
    return (mxcsr & 0x0000e040u) == 0 && // rounding, FTZ, DAZ
           (mxcsr & 0x00001f80u) == 0x00001f80u && // all SSE traps masked
           (control & 0x0c00u) == 0 && // x87 nearest
           (control & 0x003fu) == 0x003fu; // all x87 traps masked
#else
    return false;
#endif
}

// Hex coefficients are intended RN-binary64 values of exact 1/j!.
// Frozen Decimal oracle MUST verify this provenance before numerical admission.
template<int Degree> inline double taylor(double r) noexcept {
    static_assert(Degree == 7 || Degree == 9 || Degree == 11);
    double p;
    if constexpr (Degree == 11) {
        p = 0x1.ae64567f544e4p-26; // 1/11!
        p = std::fma(r, p, 0x1.27e4fb7789f5cp-22); // 1/10!
        p = std::fma(r, p, 0x1.71de3a556c734p-19); // 1/9!
        p = std::fma(r, p, 0x1.a01a01a01a01ap-16); // 1/8!
    } else if constexpr (Degree == 9) {
        p = 0x1.71de3a556c734p-19;
        p = std::fma(r, p, 0x1.a01a01a01a01ap-16);
    }
    if constexpr (Degree == 7) p = 0x1.a01a01a01a01ap-13; // 1/7!
    else p = std::fma(r, p, 0x1.a01a01a01a01ap-13);
    p = std::fma(r, p, 0x1.6c16c16c16c17p-10); // 1/6!
    p = std::fma(r, p, 0x1.1111111111111p-7); // 1/5!
    p = std::fma(r, p, 0x1.5555555555555p-5); // 1/4!
    p = std::fma(r, p, 0x1.5555555555555p-3); // 1/3!
    p = std::fma(r, p, 0x1p-1); // 1/2!
    p = std::fma(r, p, 0x1p+0); // 1/1!
    return std::fma(r, p, 0x1p+0); // 1/0!
}
} // namespace bounded_exp_detail

// Generic finite [-64,64] exp attempt. Failure is transactional; the caller
// invokes its ORIGINAL std::exp expression. No clamping, table, allocation,
// history, mutable cache or added sample queue. FP flags may differ from libm.
// Nearest degree7/9 are retained rejected attempts: they have downward real
// range-boundary jumps and MUST NOT be promoted through strict monotonic gates.
namespace bounded_exp_detail {
template<int Degree, ExpReduction Reduction, bool CheckEnvironment>
inline bool tryKernel(double x, double& output) noexcept {
    static_assert((Reduction == ExpReduction::nearest && (Degree == 7 || Degree == 9)) ||
                  (Reduction == ExpReduction::floor && (Degree == 9 || Degree == 11)));
    if constexpr (sizeof(double) != 8 || CHAR_BIT != 8 || FLT_EVAL_METHOD != 0 ||
                  !std::numeric_limits<double>::is_iec559 ||
                  std::numeric_limits<double>::radix != 2 ||
                  std::numeric_limits<double>::digits != 53 ||
                  std::numeric_limits<double>::max_exponent != 1024) {
        return false;
    } else {
        // Bit validation contains even signaling NaNs before floating arithmetic.
        if ((bits(x) & 0x7fffffffffffffffull) > 0x4050000000000000ull) return false;
        if constexpr (CheckEnvironment) if (!supportedEnvironment()) return false;
        constexpr double inverseLn2 = 0x1.71547652b82fep+0;
        constexpr double ln2High = 0x1.62e42fefa39efp-1;
        constexpr double ln2Low = 0x1.abc9e3b39803fp-56;
        const double quotient = std::fma(x, inverseLn2, 0.0);
        const double rounded = Reduction == ExpReduction::floor ?
            std::floor(quotient) : std::nearbyint(quotient);
        const int n = static_cast<int>(rounded); // bounded by the bit-domain check
        if (n < -93 || n > 92) return false;
        double r = std::fma(-static_cast<double>(n), ln2High, x);
        r = std::fma(-static_cast<double>(n), ln2Low, r);
        if constexpr (Reduction == ExpReduction::floor) {
            // Quotient rounding may choose the neighboring interval. Fall back
            // at its sliver instead of extrapolating or changing the input.
            const auto rb = bits(r);
            if (((rb >> 63) != 0 && (rb << 1) != 0) ||
                (rb & 0x7fffffffffffffffull) > bits(ln2High)) return false;
        } else {
            if ((bits(r) & 0x7fffffffffffffffull) > bits(0.346574)) return false;
        }
        const double p = taylor<Degree>(r);
        const double scale = fromBits(std::uint64_t(n + 1023) << 52);
        const double value = p * scale; // exact binary scaling in proven range
        const auto encoded = bits(value);
        if ((encoded >> 63) != 0 ||
            ((encoded >> 52) & 0x7ffu) == 0 ||
            ((encoded >> 52) & 0x7ffu) == 0x7ffu) return false;
        output = value;
        return true;
    }
}
} // namespace bounded_exp_detail

template<int Degree = 11, ExpReduction Reduction = ExpReduction::floor>
inline bool tryExp(double x, double& output) noexcept {
    return bounded_exp_detail::tryKernel<Degree, Reduction, true>(x, output);
}

// Additive explicit normal-input API. The original tryExp/Prepared APIs above
// retain their no-flushing contract. Subnormal x rejects transactionally; call
// the original std::exp on failure. ARM FZ may be either0 or1 only because every
// accepted kernel operand/result is normal orzero (see worker099 proof).
inline bool normalExpEnvironment() noexcept {
#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
    return false;
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
    std::uint64_t fpcr;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    constexpr std::uint64_t forbidden =
        (std::uint64_t(3) << 22) | (std::uint64_t(1) << 19) |
        (std::uint64_t(1) << 25) | (std::uint64_t(0x1f) << 8) |
        (std::uint64_t(1) << 15) | std::uint64_t(3);
    return (fpcr & forbidden) == 0;
#else
    return bounded_exp_detail::supportedEnvironment();
#endif
}
template<int Degree = 9>
inline bool tryNormalDomainExp(double x, double& output) noexcept {
    static_assert(Degree == 9 || Degree == 11);
    const auto absolute = bounded_exp_detail::bits(x) & 0x7fffffffffffffffull;
    if (absolute > 0x4050000000000000ull ||
        (absolute != 0 && absolute < 0x0010000000000000ull)) return false;
    if (!normalExpEnvironment()) return false;
    return bounded_exp_detail::tryKernel<Degree, ExpReduction::floor, false>(x, output);
}

// Alternate prospective performance policy: prepare on the ACTUAL processing
// thread, then retain the same nearest/masked-traps/no-flushing environment for
// this owner's entire use. prepare on another thread is insufficient. The
// caller must stop using it before that environment changes. No thread identity
// or per-call environment query enforces this lifetime. Arbitrary DAW/host-thread
// FP lifetimes are UNQUALIFIED. This opt-in owner is not an automatic fallback.
template<int Degree = 11, ExpReduction Reduction = ExpReduction::floor>
class PreparedBoundedExp {
public:
    bool prepare() noexcept {
        valid_ = bounded_exp_detail::supportedEnvironment() &&
            sizeof(double) == 8 && CHAR_BIT == 8 && FLT_EVAL_METHOD == 0 &&
            std::numeric_limits<double>::is_iec559 &&
            std::numeric_limits<double>::radix == 2 &&
            std::numeric_limits<double>::digits == 53 &&
            std::numeric_limits<double>::max_exponent == 1024;
        return valid_;
    }
    void reset() noexcept { valid_ = false; }
    bool prepared() const noexcept { return valid_; }
    bool tryExp(double x, double& output) const noexcept {
        return valid_ && bounded_exp_detail::tryKernel<Degree, Reduction, false>(x, output);
    }
private:
    bool valid_ = false;
};
} // namespace dsp_lab::runtime::experimental
