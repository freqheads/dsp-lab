// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>

namespace dsp_lab::runtime {
// Two independent binary64 lanes. Expressions preserve the caller's grouping
// and contraction policy. Clang/GCC expose vector arithmetic to the backend;
// other compilers (or the explicit scalar policy) use the same lane equations.
// No dynamic allocation, alignment requirement on caller storage, state or IO.
class DoublePair {
public:
    DoublePair() noexcept : values{0.,0.} {}
    explicit DoublePair(double value) noexcept : values{value,value} {}
    DoublePair(double first,double second) noexcept : values{first,second} {}
    double operator[](std::size_t lane) const noexcept {return values[lane];}
    friend DoublePair operator+(DoublePair a,DoublePair b) noexcept {
#if (defined(__clang__) || defined(__GNUC__)) && !defined(DSP_LAB_FORCE_SCALAR_PAIRS)
        DoublePair result;result.values=a.values+b.values;return result;
#else
        return {a[0]+b[0],a[1]+b[1]};
#endif
    }
    friend DoublePair operator-(DoublePair a,DoublePair b) noexcept {
#if (defined(__clang__) || defined(__GNUC__)) && !defined(DSP_LAB_FORCE_SCALAR_PAIRS)
        DoublePair result;result.values=a.values-b.values;return result;
#else
        return {a[0]-b[0],a[1]-b[1]};
#endif
    }
    friend DoublePair operator*(DoublePair a,DoublePair b) noexcept {
#if (defined(__clang__) || defined(__GNUC__)) && !defined(DSP_LAB_FORCE_SCALAR_PAIRS)
        DoublePair result;result.values=a.values*b.values;return result;
#else
        return {a[0]*b[0],a[1]*b[1]};
#endif
    }
    friend DoublePair operator/(DoublePair a,DoublePair b) noexcept {
#if (defined(__clang__) || defined(__GNUC__)) && !defined(DSP_LAB_FORCE_SCALAR_PAIRS)
        DoublePair result;result.values=a.values/b.values;return result;
#else
        return {a[0]/b[0],a[1]/b[1]};
#endif
    }
    // Matches std::max(a,b): equal and unordered comparisons retain a,
    // including its signed zero and NaN payload. No fast-math assumptions.
    friend DoublePair maximum(DoublePair a,DoublePair b) noexcept {
#if (defined(__clang__) || defined(__GNUC__)) && !defined(DSP_LAB_FORCE_SCALAR_PAIRS)
        DoublePair result;result.values=(a.values<b.values)?b.values:a.values;return result;
#else
        return {a[0]<b[0]?b[0]:a[0],a[1]<b[1]?b[1]:a[1]};
#endif
    }
private:
#if (defined(__clang__) || defined(__GNUC__)) && !defined(DSP_LAB_FORCE_SCALAR_PAIRS)
    using Values=double __attribute__((vector_size(16)));
    Values values;
#else
    double values[2];
#endif
};
} // namespace dsp_lab::runtime
