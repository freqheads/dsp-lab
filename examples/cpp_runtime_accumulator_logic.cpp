// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_logic.hpp>
#include <cstdio>
#include <initializer_list>
int main() {
    const auto result = dsp_lab::runtime::andDsp56300Accumulator56(
        {0xababcdef012345ULL, 0x8880ffu}, 0x0f0000u);
    if (!result) return 1;
    std::printf("%014llx %06x\n",
        static_cast<unsigned long long>(result->accumulator), result->status);
    const auto left = dsp_lab::runtime::logicalShiftLeftOneDsp56300Accumulator24(*result);
    const auto right = dsp_lab::runtime::logicalShiftRightOneDsp56300Accumulator24(*result);
    if (!left || !right) return 1;
    for (const auto& shifted : {*left, *right})
        std::printf("%014llx %06x\n",
            static_cast<unsigned long long>(shifted.accumulator), shifted.status);
}
