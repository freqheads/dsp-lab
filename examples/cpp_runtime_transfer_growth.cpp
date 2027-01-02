#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <iostream>
int main(){
 using Value=dsp_lab::runtime::Dsp56300Accumulator56;
 // Synthetic complete snapshots for this example. Real callers must read both
 // actual accumulators and the same full SR at the correct transfer boundary.
 const auto growth=dsp_lab::runtime::classifyDsp56300TransferGrowth56(
  Value{0x400000000000ULL,0x300},Value{0,0x300});
 if(!growth)return 1;
 const auto missing=dsp_lab::runtime::classifyDsp56300TransferGrowth56(
  Value{0x400000000000ULL,0x300},std::nullopt);
 if(missing)return 2;
 std::cout<<growth->aGrowth<<' '<<growth->bGrowth<<'\n';
}
