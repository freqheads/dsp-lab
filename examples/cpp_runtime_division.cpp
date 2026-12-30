// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_division.hpp>
#include <cstdio>
int main() {
    const auto result = dsp_lab::runtime::nonRestoringDivide56x24(
        {0xc000, false, false, false}, 0x400, 12);
    if (!result) return 1;
    std::printf("raw56 %014llx carry %u\n",
        static_cast<unsigned long long>(result->accumulator), unsigned(result->carry));
}
