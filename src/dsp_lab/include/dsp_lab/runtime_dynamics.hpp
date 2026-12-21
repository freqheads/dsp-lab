// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_smoothing.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace dsp_lab::runtime {
// Finite audio is unchanged; NaN becomes zero, infinity saturates to T max.
template <class T> inline T finiteSaturate(T input) noexcept {
    if (std::isfinite(input))
        return input;
    if (std::isnan(input))
        return T(0);
    return std::copysign(std::numeric_limits<T>::max(), input);
}
// Rectified linked detector. Inputs must be finite (contain them upstream).
template <class T> inline T stereoPeak(T left, T right) noexcept {
    return std::max(std::abs(left), std::abs(right));
}
// Log/exp callbacks allow the caller to preserve its chosen approximation.
// inverseRatio=.1 implements 10:1; <=threshold passes at unity.
template <class T, class Log2, class Exp2>
inline T compressorReduction(T level, T threshold, T inverseRatio, Log2 log2, Exp2 exp2) noexcept {
    if (std::isnan(level) || !(threshold > T(0)) || !std::isfinite(threshold))
        return T(1);
    level = finiteSaturate(level);
    if (threshold > level)
        return T(1);
    const T ratio = finiteSaturate(level / threshold);
    if (!(ratio > T(0)))
        return T(0);
    const T logarithm = log2(ratio);
    return exp2(std::fma(inverseRatio, logarithm, -logarithm));
}
// Normalized odd tanh knee; no hidden oversampling or lookahead.
template <class T> inline T softClip(T input, T knee) noexcept {
    input = finiteSaturate(input);
    knee = std::isfinite(knee) ? std::clamp(knee, T(0), T(1)) : T(1);
    if (std::abs(input) < knee)
        return input;
    const T span = T(1) - knee;
    if (!(span > T(0)))
        return std::clamp(input, T(-1), T(1));
    const T above = (std::abs(input) - knee) / span;
    const T magnitude = std::fma(std::tanh(above), span, knee);
    return std::copysign(magnitude, input);
}
// Biased rational saturation, with independent drive/bias/compensation scales.
template <class T>
inline T rationalDrive(T x, T amount, T biasScale, T driveScale, T compensationScale) noexcept {
    const T bias = biasScale * amount, v = x * (T(1) + amount * driveScale) + bias;
    const T clipped =
        (v / (T(1) + std::fabs(v)) - bias / (T(1) + bias)) / (T(1) + amount * compensationScale);
    return x + (clipped - x) * amount;
}
// Envelope-controlled reciprocal gain law; settings/units belong to the caller.
template <class T>
inline T reciprocalControl(T x, T &envelope, T weight, T attack, T release, T threshold, T knee,
                           T floor) noexcept {
    envelope = asymmetricEnvelope(envelope, x, attack, release);
    const T bias = threshold * knee;
    const T driven = envelope * weight;
    const T sum = driven + bias;
    const T den = threshold > sum ? threshold : sum;
    const T ratio = threshold / den;
    return ratio > floor ? ratio : floor;
}
} // namespace dsp_lab::runtime
