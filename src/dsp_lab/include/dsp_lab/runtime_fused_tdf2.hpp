// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
namespace dsp_lab::runtime {
// Normalized real biquad, explicit fused transposed-direct-form-II arithmetic.
// Caller owns coefficients and two persistent states. Zero initialization resets
// the filter. No allocation, clipping, denormal suppression, or added delay.
// Each operation is binary64 std::fma; the b1*x+z2 inner term is fused first.
inline double biquadFusedTdf2(double x,double b0,double b1,double b2,
                             double a1,double a2,double& z1,double& z2) noexcept {
    const double y=std::fma(b0,x,z1);
    z1=std::fma(-a1,y,std::fma(b1,x,z2));
    z2=std::fma(-a2,y,b2*x);
    return y;
}
}
