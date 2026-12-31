// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <cstdlib>
#include <iostream>
#include <limits>
namespace rt = dsp_lab::runtime;
using Coefficients = rt::FixedFirstOrder24Q22Coefficients;
using State = rt::FixedFirstOrder24Q22State;
static_assert(noexcept(rt::fixedFirstOrder24Q22Floor(0, Coefficients{}, std::declval<State&>())));
int main() {
    // Transfer extremes, including values beyond this recurrence's bounds.
    const auto extremes = rt::floorShiftClampI64x2<22,24>(
        {std::numeric_limits<std::int64_t>::min(), std::numeric_limits<std::int64_t>::max()});
    if (extremes[0] != -8388608 || extremes[1] != 8388607) std::abort();
    State reset{7,-9}; reset.reset(); reset.reset();
    if (reset.previousInput || reset.previousOutput) std::abort();
    // Persistent, unequal interleaved streams; explicit reset and live changes.
    State states[2]{{11,-13},{-17,19}}, expected[2]{{11,-13},{-17,19}};
    for (int i=0; i<8192; ++i) {
        const auto ch=i%2;
        if (i%257==0) { states[ch].reset(); expected[ch]={}; }
        const Coefficients c = i%3==0 ? Coefficients{8388607,-8388608,8388607}
            : Coefficients{2097152,0,2097152};
        const std::int32_t x=(i*7919)%16777216-8388608;
        auto& e=expected[ch];
        const auto sum=std::int64_t(c.b0)*x+std::int64_t(c.b1)*e.previousInput
            +std::int64_t(c.feedback)*e.previousOutput;
        auto y=sum/4194304;
        if (sum%4194304<0) --y;
        y=y < -8388608 ? -8388608 : (y>8388607 ? 8388607 : y);
        e={x,static_cast<std::int32_t>(y)};
        if (rt::fixedFirstOrder24Q22Floor(x,c,states[ch])!=y
            || states[ch].previousInput!=e.previousInput
            || states[ch].previousOutput!=e.previousOutput) std::abort();
    }
    Coefficients c; State s; std::int32_t x;
    while (std::cin >> c.b0 >> c.b1 >> c.feedback >> x >> s.previousInput >> s.previousOutput) {
        const auto y = rt::fixedFirstOrder24Q22Floor(x,c,s);
        std::cout << y << ' ' << s.previousInput << ' ' << s.previousOutput << '\n';
    }
    return std::cin.eof() ? 0 : 1;
}
