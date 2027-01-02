// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_unary.hpp>
#include <iostream>
int main() {
    const dsp_lab::runtime::Dsp56300Accumulator56 actual{0xfffffffffffffeULL, 0x301};
    const auto negated=dsp_lab::runtime::negateDsp56300Accumulator56(actual);
    const auto magnitude=dsp_lab::runtime::absoluteDsp56300Accumulator56(actual);
    if(!negated||!magnitude)return 1;
    std::cout<<std::hex<<negated->accumulator<<' '<<negated->status<<' '
             <<magnitude->accumulator<<' '<<magnitude->status<<'\n';
}
