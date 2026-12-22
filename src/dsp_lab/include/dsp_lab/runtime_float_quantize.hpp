// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <cstring>
#include <limits>
namespace dsp_lab::runtime {
// Quantize positive normal IEEE binary32 values by dropping Drop low mantissa
// bits. Nearest selects half-up rounding (not ties-to-even). Values whose
// rounded encoding would overflow are unchanged. Negative values, signed zero,
// subnormals, infinities and NaN encodings pass through without arithmetic.
// Stateless; no reset, allocation, locking or sample delay. Callers own gain
// domain validation and filter-cache invalidation. Unity remains exact.
template<unsigned Drop,bool Nearest> inline float quantizePositiveFloat(float x) noexcept {
 static_assert(Drop>0 && Drop<23);static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
 std::uint32_t b;std::memcpy(&b,&x,4);if(b<0x00800000u||b>=0x7f800000u)return x;
 constexpr auto mask=(1u<<Drop)-1;const auto q=(b+(Nearest?(1u<<(Drop-1)):0u))&~mask;
 if(q<0x00800000u||q>=0x7f800000u)return x;
 float result;std::memcpy(&result,&q,4);return result;
}
}
