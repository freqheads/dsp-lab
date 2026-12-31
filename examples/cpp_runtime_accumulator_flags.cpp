#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <iostream>
int main(){const auto result=dsp_lab::runtime::addDsp56300Accumulator56({0xffffffffffffffULL,0},1);if(!result)return 1;const auto phase=dsp_lab::runtime::classifyDsp56300Accumulator56(0x1000000000000ULL,dsp_lab::runtime::Dsp56300Scaling::none);if(!phase||!phase->extension)return 2;std::cout<<std::hex<<result->accumulator<<' '<<result->status<<'\n';}
