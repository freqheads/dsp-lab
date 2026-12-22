// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstddef>
namespace dsp_lab::runtime {
enum class BiquadArithmetic { sequential, grouped, fused };
// Five normalized coefficients (a0=1), with explicit arithmetic policy.
// History commits and invalid-output policy remain with the caller so a filter
// can retain separate biased current input and unbiased input history.
template <BiquadArithmetic Form, class T>
inline T biquadValue(T x, T b0, T b1, T b2, T a1, T a2, T x1, T x2, T y1, T y2) noexcept {
    if constexpr (Form == BiquadArithmetic::fused) {
        T y = b0 * x;
        y = std::fma(b1, x1, y);
        y = std::fma(b2, x2, y);
        y = std::fma(-a1, y1, y);
        return std::fma(-a2, y2, y);
    } else if constexpr (Form == BiquadArithmetic::grouped) {
        const T feed = b1 * x1 + b2 * x2;
        const T back = a2 * y2 + a1 * y1;
        const T residual = feed - back;
        return residual + b0 * x;
    } else
        return b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
}
template <class T>
inline T biquadTransposed(T x, T b0, T b1, T b2, T a1, T a2, T &z1, T &z2,
                          T zeroBelow = T(0)) noexcept {
    const T y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    if (std::abs(z1) < zeroBelow)
        z1 = T(0);
    if (std::abs(z2) < zeroBelow)
        z2 = T(0);
    return y;
}
// One-pole DC rejection; state updates intentionally follow the output sum.
template <class T> inline T dcBlock(T input, T &previousInput, T &previousOutput, T pole) noexcept {
    const T y = input - previousInput + pole * previousOutput;
    previousInput = input;
    previousOutput = y;
    return y;
}
// In-place DF1 section with delayed feed-forward term added last. Coefficients
// and every history value remain T; no contraction, suppression or tail policy
// is added. Input/output storage contains count samples, with no extra latency.
// The caller owns normalized coefficients, history, allocation and containment.
template <class T>
inline void biquadDf1DelayedLastBlock(T* samples, std::size_t count,
    T b0, T b1, T b2, T a1, T a2,
    T& previousInput, T& delayedInput, T& delayedOutput, T& previousOutput) noexcept {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
    T x1=previousInput,x2=delayedInput,y2=delayedOutput,y1=previousOutput;
    for(std::size_t i=0;i<count;++i) {
        const T x=samples[i];
        const T delayed=b2*x2;
        const T direct=b0*x;
        const T previous=b1*x1;
        const T feedback=a2*y2+a1*y1;
        const T y=((direct+previous)-feedback)+delayed;
        x2=x1;x1=x;y2=y1;y1=y;samples[i]=y;
    }
    previousInput=x1;delayedInput=x2;delayedOutput=y2;previousOutput=y1;
}
} // namespace dsp_lab::runtime
