// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_integer.hpp>
#include <cstdio>

int main() {
    using dsp_lab::runtime::roundShiftEvenClampI64x2;
    // 6/4 and -10/4 are both ties: round to the nearest even integers.
    const auto ties = roundShiftEvenClampI64x2<2, 16>({6, -10});
    // Large valid inputs saturate before narrowing, then clamp to signed16.
    const auto clamped = roundShiftEvenClampI64x2<8, 16>(
        {std::int64_t{1} << 50, -(std::int64_t{1} << 50)});
    std::printf("%d %d\n%d %d\n", ties[0], ties[1], clamped[0], clamped[1]);
}
