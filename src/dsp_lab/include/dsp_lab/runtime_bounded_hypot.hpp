// SPDX-License-Identifier: MIT
// Explicit opt-in bounded approximation; absent from the runtime umbrella.
#pragma once
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
#error bounded_normal_hypot_requires_no_fast_math_or_finite_only
#endif
namespace dsp_lab::runtime::experimental {
// Caller promise, NOT a runtime FP-mode check. Maintain IEEE binary64 RNE,
// masked traps and stable compiler/denormal policy for the entire operation.
// ARM FZ may be0 or1 because every accepted operand/result is normal orzero.
struct HypotRnePolicy {};
struct BoundedHypotResult { double value; bool fastUsed; };
namespace bounded_hypot_detail {
inline std::uint64_t bits(double x) noexcept { std::uint64_t b;std::memcpy(&b,&x,sizeof b);return b; }
}
// Arguments/results have caller-owned linear units. Fixed peak domain[2^-48,
// 2^48]; each nonzero component must additionally be>=2^-511. This latter
// guard is essential: a bound on max(abs(x),abs(y)) alone does NOT prevent
// a tiny minor component's independently rounded square from underflowing.
// Validation uses representations before any floating arithmetic. Rejection
// calls the original std::hypot(x,y), including zero/nonfinite/quiet/extreme
// values. Fast arithmetic is a declared bounded approximation; errno and
// exception/status/trap parity with the library hypot is not reproduced.
inline BoundedHypotResult boundedNormalHypot(double x,double y,HypotRnePolicy) noexcept {
 if constexpr(sizeof(double)!=8 || CHAR_BIT!=8 || FLT_EVAL_METHOD!=0 ||
              !std::numeric_limits<double>::is_iec559 || std::numeric_limits<double>::digits!=53 ||
              std::numeric_limits<double>::radix!=2 || std::numeric_limits<double>::max_exponent!=1024) {
  return {std::hypot(x,y),false};
 } else {
  constexpr std::uint64_t Signless=UINT64_C(0x7fffffffffffffff);
  constexpr std::uint64_t PeakLow=UINT64_C(0x3cf0000000000000); //2^-48
  constexpr std::uint64_t PeakHigh=UINT64_C(0x42f0000000000000); //2^48
  constexpr std::uint64_t ComponentLow=UINT64_C(0x2000000000000000); //2^-511
  const auto a=bounded_hypot_detail::bits(x)&Signless,b=bounded_hypot_detail::bits(y)&Signless;
  const auto peak=a>b?a:b;
  if(peak<PeakLow || peak>PeakHigh || (a!=0 && a<ComponentLow) || (b!=0 && b<ComponentLow))
   return {std::hypot(x,y),false};
  const double squaredY=y*y;
  const double sum=std::fma(x,x,squaredY);
  return {std::sqrt(sum),true};
 }
}
}
