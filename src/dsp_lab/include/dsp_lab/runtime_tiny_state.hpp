// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <type_traits>

namespace dsp_lab::runtime {
// Intentional approximation: replace finite nonzero magnitudes strictly below
// a finite positive threshold by same-sign zero. Existing zeros and nonfinites
// retain their bits. Caller owns cadence and invalidates dependent certificates
// after a true return. No allocations, locks, coefficient changes or latency.
template<class T> bool pruneTinyState(T& state,T threshold) noexcept {
    static_assert(std::is_floating_point_v<T>);
    if(std::isfinite(threshold) && threshold>T(0) && std::isfinite(state) &&
       state!=T(0) && std::abs(state)<threshold) {
        state=std::copysign(T(0),state);
        return true;
    }
    return false;
}
}
