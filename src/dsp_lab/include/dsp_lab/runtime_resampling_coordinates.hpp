// SPDX-License-Identifier: MIT
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
namespace dsp_lab::runtime {
// Explicit policies for FloatStoredSincReader's borrowed coordinate view only.
enum class SincGeometryPolicy { legacyLongDouble, exactIntegerWhenAvailable };
enum class SincPeriodicWrapPolicy { legacyFmod, skipWrappedNormal };
namespace detail {
inline constexpr bool sincHasExactSizeLongDouble =
    std::numeric_limits<long double>::radix==2 &&
    std::numeric_limits<long double>::digits>=std::numeric_limits<std::size_t>::digits;
template<int Power>
inline bool sincIntegerSizeExceedsBinaryPower(std::size_t size) noexcept {
    static_assert(Power>=0 && Power<std::numeric_limits<long double>::max_exponent,
                  "Unsupported binary geometry power");
    if constexpr(Power>=std::numeric_limits<std::size_t>::digits)return false;
    else return size>(std::size_t{1}<<Power);
}
} // namespace detail
// Eligibility only. Caller first validates a positive finite period, original
// coordinate domain and dimension. Both signed zeros are accepted; nonzero
// subnormals retain the original fmod path even under ARM FZ. No table access,
// allocation, state, FP-environment mutation or added latency occurs here.
inline bool periodicCoordinateAlreadyWrapped(double position,double period) noexcept {
    static_assert(std::numeric_limits<double>::is_iec559 && sizeof(double)==sizeof(std::uint64_t),
                  "Periodic shortcut requires IEEE binary64");
    std::uint64_t bits=0;std::memcpy(&bits,&position,sizeof(position));
    const auto magnitude=bits&UINT64_C(0x7fffffffffffffff);
    const bool zero=magnitude==0;
    const bool positiveNormal=bits>=UINT64_C(0x0010000000000000) &&
                              bits<UINT64_C(0x7ff0000000000000);
    return zero || (positiveNormal && position<period);
}
} // namespace dsp_lab::runtime
