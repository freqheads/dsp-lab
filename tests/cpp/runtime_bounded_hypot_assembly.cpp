// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_bounded_hypot.hpp>
#include <complex>
extern "C" __attribute__((noinline)) double literal_complex_magnitude(double x,double y){return std::abs(std::complex<double>(x,y));}
extern "C" __attribute__((noinline)) double proposed_magnitude(double x,double y){return dsp_lab::runtime::experimental::boundedNormalHypot(x,y,{}).value;}
