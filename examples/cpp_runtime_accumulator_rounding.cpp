// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_rounding.hpp>
#include <iostream>
int main(){
 // The caller supplies actual SR. These synthetic inputs exercise its two
 // rounding modes at the exact positive half-way point with no scaling.
 const auto even=dsp_lab::runtime::roundDsp56300Accumulator56({0x800000,0});
 const auto positive=dsp_lab::runtime::roundDsp56300Accumulator56({0x800000,0x200000});
 if(!even||!positive)return 1;
 std::cout<<std::hex<<even->accumulator<<' '<<positive->accumulator<<'\n';
}
