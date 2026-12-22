// SPDX-License-Identifier: MIT
// This adapter requires the separately supplied GPL-3.0-or-later Vital header.
// Distributing a program using it requires complying with Vital's GPL terms.
#pragma once

#if !defined(DSP_LAB_ENABLE_VITAL) || !DSP_LAB_ENABLE_VITAL
#error "runtime_vital.hpp requires explicit DSP_LAB_ENABLE_VITAL=1 opt-in"
#else

#include <array>
#include <cstddef>
#include <limits>

// Vital's AArch32 division implementation must avoid AArch64-only vdivq_f32.
// Restore caller macro state after processing the external header.
#if defined(__arm__) && !defined(__aarch64__) && !defined(NEON_ARM32)
#define NEON_ARM32 1
#define DSP_LAB_VITAL_UNDEFINE_NEON_ARM32 1
#endif
#ifndef force_inline
#define DSP_LAB_VITAL_UNDEFINE_FORCE_INLINE 1
#endif
#ifndef vector_call
#define DSP_LAB_VITAL_UNDEFINE_VECTOR_CALL 1
#ifdef force_inline
#define vector_call
#endif
#endif

// The pinned upstream uses intentionally flat initializers for union arrays.
// Limit that external warning exception to its include, retaining consumer
// -Werror policy for this adapter and the remainder of the translation unit.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-braces"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-braces"
#endif

#ifdef DSP_LAB_VITAL_HEADER_PATH
// CMake/Python setup APIs bind this to the exact file whose digest they check.
#include DSP_LAB_VITAL_HEADER_PATH
#else
// Direct compiler users verify the source lock before supplying include flags.
#include <poly_values.h>
#endif

#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#ifdef DSP_LAB_VITAL_UNDEFINE_NEON_ARM32
#undef NEON_ARM32
#undef DSP_LAB_VITAL_UNDEFINE_NEON_ARM32
#endif
#ifdef DSP_LAB_VITAL_UNDEFINE_FORCE_INLINE
#undef force_inline
#undef DSP_LAB_VITAL_UNDEFINE_FORCE_INLINE
#endif
#ifdef DSP_LAB_VITAL_UNDEFINE_VECTOR_CALL
#undef vector_call
#undef DSP_LAB_VITAL_UNDEFINE_VECTOR_CALL
#endif

namespace dsp_lab::runtime {

// Four independent float32 interpolations, with no clamp or state. Compile with
// -ffp-contract=off when comparing bits with the same scalar operation order.
// The caller owns nonfinite/overflow/denormal policy and any double conversion.
[[nodiscard]] inline std::array<float, 4> vitalInterpolate4(
    const std::array<float, 4>& from,
    const std::array<float, 4>& to,
    const std::array<float, 4>& fraction) noexcept {
  static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559 &&
                std::numeric_limits<float>::digits == 24,
                "Vital interpolation requires IEEE binary32 float");
  static_assert(vital::poly_float::kSize == 4,
                "The reviewed Vital backend requires four SIMD lanes");
  const vital::poly_float lower(vital::poly_float::load(from.data()));
  const vital::poly_float upper(vital::poly_float::load(to.data()));
  const vital::poly_float weight(vital::poly_float::load(fraction.data()));
  const vital::poly_float delta = upper - lower;
  const vital::poly_float product = delta * weight;
  const vital::poly_float result = lower + product;
  return {{result[0], result[1], result[2], result[3]}};
}

}  // namespace dsp_lab::runtime

#endif
