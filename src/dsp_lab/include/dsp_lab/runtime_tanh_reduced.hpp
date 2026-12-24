#pragma once
#include <cmath>
namespace dsp_lab::runtime {
// Dimensionless signed input; caller retains the sound-specific knee mapping.
inline float tanhReducedFloat(float x) noexcept {
 if (std::isnan(x)) return x;
 const float a=std::abs(x);
 if (a<0x1p-12f) return x; // preserve tiny/subnormal signed words
 if (a>=10.f) return std::copysign(1.f,x);
 const float q=a*.25f,z=q*q;
 const float numerator=std::fma(z,std::fma(z,378.f+z,17325.f),135135.f);
 const float denominator=std::fma(z,std::fma(z,std::fma(28.f,z,3150.f),62370.f),135135.f);
 float t=q*numerator/denominator;
 t=(2.f*t)/std::fma(t,t,1.f);
 t=(2.f*t)/std::fma(t,t,1.f);
 return std::copysign(t,x);
}
}
