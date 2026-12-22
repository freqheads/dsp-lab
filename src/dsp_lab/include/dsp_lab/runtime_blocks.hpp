// SPDX-License-Identifier: MIT
#pragma once
#include "runtime_filters.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace dsp_lab::runtime {
enum class BlockBackend { portable, cmsisNeon };
enum class TransposedArithmetic { separate, fused };

namespace detail {
void cmsisBiquadF64(std::uint8_t stages, const double* coefficients, double* state,
                    const double* input, double* output, std::uint32_t frames) noexcept;
void cmsisMultiplyF32(const float* first, const float* second, float* output,
                       std::uint32_t frames) noexcept;

// Explicitly mirrors the NEON DF2T state-update order. Positive feedback signs
// are supplied here; the public class always accepts subtractive a1/a2.
inline double transposedFused(double input, const double* c, double& z1, double& z2) noexcept {
    const double direct = c[0] * input;
    const double output = direct + z1;
    z1 = std::fma(c[3], output, std::fma(c[1], input, z2));
    z2 = std::fma(c[4], output, std::fma(c[2], input, 0.));
    return output;
}
#if defined(DSP_LAB_HAS_CMSIS_NEON) && DSP_LAB_HAS_CMSIS_NEON
inline constexpr bool cmsisNeonAvailable = true;
#else
inline constexpr bool cmsisNeonAvailable = false;
#endif
}

// Caller serializes state/coefficients and supplies stable finite normalized
// coefficients. No lookahead, normalization, smoothing, allocations or locks.
// Coefficients are fixed during each process call; updates retain filter state.
template<std::size_t Stages, BlockBackend Backend = BlockBackend::portable,
         TransposedArithmetic Arithmetic = TransposedArithmetic::separate>
class BiquadCascadeF64 {
    static_assert(Stages >= 1 && Stages <= 255, "stage count must be 1..255");
    static_assert(Backend == BlockBackend::portable || Backend == BlockBackend::cmsisNeon,
                  "unsupported backend");
    static_assert(Arithmetic == TransposedArithmetic::separate || Arithmetic == TransposedArithmetic::fused,
                  "unsupported arithmetic");
    static_assert(Backend != BlockBackend::cmsisNeon || Arithmetic == TransposedArithmetic::fused,
                  "CMSIS NEON requires explicit fused arithmetic");
    static_assert(Backend != BlockBackend::cmsisNeon || detail::cmsisNeonAvailable,
                  "link DSPLab::cmsis_runtime to enable the CMSIS backend");
public:
    using Coefficients = std::array<double, 5>; // b0,b1,b2,a1,a2; a0=1, feedback subtracted
    using State = std::array<double, 2 * Stages>; // DF2T z1,z2 per section
    BiquadCascadeF64() noexcept {
        // Direct initialization avoids GCC 11's failing optimization of the
        // nested public-setter loop at the 255-stage fused boundary. Retain
        // the same unity values, including negative-zero feedback signs.
        for (std::size_t i = 0; i < Stages; ++i) {
            coefficients_[i * 5] = 1.;
            if constexpr (Arithmetic == TransposedArithmetic::fused) {
                coefficients_[i * 5 + 3] = -0.;
                coefficients_[i * 5 + 4] = -0.;
            }
        }
    }
    bool setCoefficients(std::size_t stage, const Coefficients& coefficients) noexcept {
        if (stage >= Stages) return false;
        auto* target = coefficients_.data() + stage * 5;
        target[0] = coefficients[0];
        target[1] = coefficients[1];
        target[2] = coefficients[2];
        if constexpr (Arithmetic == TransposedArithmetic::fused) {
            target[3] = -coefficients[3];
            target[4] = -coefficients[4];
        } else {
            target[3] = coefficients[3];
            target[4] = coefficients[4];
        }
        return true;
    }
    void reset() noexcept { state_.fill(0.); }
    const State& state() const noexcept { return state_; }
    void restoreState(const State& state) noexcept { state_ = state; }
    static constexpr int latencySamples() noexcept { return 0; }
    // Empty calls accept null pointers. Nonempty buffers must span frames and
    // be disjoint or exactly identical; partial overlap is not supported.
    // Invalid null/count returns false before touching state or buffers.
    bool process(const double* input, double* output, std::size_t frames) noexcept {
        if (!frames) return true;
        if (!input || !output || frames > std::numeric_limits<std::uint32_t>::max()) return false;
        if constexpr (Backend == BlockBackend::cmsisNeon) {
            detail::cmsisBiquadF64(static_cast<std::uint8_t>(Stages), coefficients_.data(),
                                  state_.data(), input, output, static_cast<std::uint32_t>(frames));
        } else {
            for (std::size_t stage = 0; stage < Stages; ++stage) {
                const auto* c = coefficients_.data() + stage * 5;
                const auto* source = stage ? output : input;
                for (std::size_t i = 0; i < frames; ++i) {
                    if constexpr (Arithmetic == TransposedArithmetic::fused)
                        output[i] = detail::transposedFused(source[i], c, state_[2 * stage], state_[2 * stage + 1]);
                    else
                        output[i] = biquadTransposed(source[i], c[0], c[1], c[2], c[3], c[4],
                                                    state_[2 * stage], state_[2 * stage + 1]);
                }
            }
        }
        return true;
    }
private:
    std::array<double, Stages * 5> coefficients_{};
    State state_{};
};

// Elementwise float multiplication, without reductions, clipping or gain fit.
// Each input/output may alias exactly; partial overlap is forbidden.
template<BlockBackend Backend = BlockBackend::portable>
inline bool multiplyF32(const float* first, const float* second, float* output, std::size_t frames) noexcept {
    static_assert(Backend == BlockBackend::portable || Backend == BlockBackend::cmsisNeon,
                  "unsupported backend");
    static_assert(Backend != BlockBackend::cmsisNeon || detail::cmsisNeonAvailable,
                  "link DSPLab::cmsis_runtime to enable the CMSIS backend");
    if (!frames) return true;
    if (!first || !second || !output || frames > std::numeric_limits<std::uint32_t>::max()) return false;
    if constexpr (Backend == BlockBackend::cmsisNeon)
        detail::cmsisMultiplyF32(first, second, output, static_cast<std::uint32_t>(frames));
    else
        for (std::size_t i = 0; i < frames; ++i) output[i] = first[i] * second[i];
    return true;
}
}
