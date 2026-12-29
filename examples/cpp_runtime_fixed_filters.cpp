// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_fixed_filters.hpp>
#include <iostream>

int main() {
    // Synthetic first-order averaging recurrence, not a device filter design.
    const dsp_lab::runtime::FixedFirstOrder24Q22Coefficients coefficients{
        1 << 21, 0, 1 << 21};
    dsp_lab::runtime::FixedFirstOrder24Q22State state;
    for (auto input : {8, 0, 0, 0})
        std::cout << dsp_lab::runtime::fixedFirstOrder24Q22(input, coefficients, state) << '\n';
    state.reset();
    return state.previousInput != 0 || state.previousOutput != 0;
}
