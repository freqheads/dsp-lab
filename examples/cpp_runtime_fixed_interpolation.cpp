#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <iostream>
int main() {
    const auto exact=dsp_lab::runtime::interpolateSigned24Accumulator(-100,100,4194304);
    const auto word=dsp_lab::runtime::floorShiftClampI64x2<24,24>({exact,0})[0];
    std::cout<<word<<'\n';
    return word!=0;
}
