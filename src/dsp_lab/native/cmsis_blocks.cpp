// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_blocks.hpp>
#include <dsp/basic_math_functions.h>
#include <dsp/filtering_functions.h>

#if !defined(ARM_MATH_NEON) || !defined(__aarch64__)
#error "This optional backend requires AArch64 NEON"
#endif

namespace dsp_lab::runtime::detail {
void cmsisBiquadF64(std::uint8_t stages, const double* coefficients, double* state,
                    const double* input, double* output, std::uint32_t frames) noexcept {
    if (frames >= 4) {
        const arm_biquad_cascade_df2T_instance_f64 instance{stages, state, coefficients};
        arm_biquad_cascade_df2T_f64(&instance, input, output, frames);
        return;
    }
    // Never send unsupported tiny callbacks to CMSIS or buffer audio to make
    // a larger block. Retain its fused state-update law and all state bits.
    for (std::uint8_t stage = 0; stage < stages; ++stage) {
        const auto* c = coefficients + stage * 5;
        const auto* source = stage ? output : input;
        for (std::uint32_t i = 0; i < frames; ++i)
            output[i] = transposedFused(source[i], c, state[stage * 2], state[stage * 2 + 1]);
    }
}
void cmsisMultiplyF32(const float* first, const float* second, float* output,
                       std::uint32_t frames) noexcept {
    if (frames >= 4) arm_mult_f32(first, second, output, frames);
    else for (std::uint32_t i = 0; i < frames; ++i) output[i] = first[i] * second[i];
}
}
