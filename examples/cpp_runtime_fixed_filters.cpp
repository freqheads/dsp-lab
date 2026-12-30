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
    // Floor preserves the negative fractional result (nearest-even gives zero).
    if (dsp_lab::runtime::fixedFirstOrder24Q22Floor(-1, coefficients, state) != -1) return 1;
    state.reset();
    // Synthetic second-order one-sample input delay, Q22 unity b1.
    const dsp_lab::runtime::FixedSecondOrder24Q22Coefficients delay{0, 1 << 22, 0, 0, 0};
    dsp_lab::runtime::FixedSecondOrder24Q22State history;
    if (dsp_lab::runtime::fixedSecondOrder24Q22(8, delay, history) != 0) return 1;
    if (dsp_lab::runtime::fixedSecondOrder24Q22(0, delay, history) != 8) return 1;
    history.reset();
    // Explicit feedforward scaling and floor transfer; feedback stays Q22.
    const dsp_lab::runtime::FixedSecondOrder24Q22Coefficients shifted{65536,0,0,0,0};
    if(dsp_lab::runtime::fixedSecondOrder24Q22ShiftedFeedforward<5,
        dsp_lab::runtime::FixedFilterRounding::floor>(-1,shifted,history)!=-1)return 1;
    history.reset();
    return history.input1 || history.input2 || history.output1 || history.output2
        || state.previousInput != 0 || state.previousOutput != 0;
}
