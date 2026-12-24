#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
namespace dsp_lab::runtime {
// Call once per frame. Window includes the newest value and N-1 predecessors.
// Compare(a,b) means a dominates b. Finite ordered values only; no allocation.
template<class T,std::size_t N,class Compare=std::greater_equal<T>>
class MonotonicWindow {
 static_assert(N>0);
 std::array<T,N> values{}; std::array<std::uint64_t,N> stamps{};
 std::size_t first=0,count=0;std::uint64_t clock=0;Compare dominates{};
 public:
 void reset(){first=count=0;clock=0;}
 T push(T value){
  if(count && clock-stamps[first]>=N){first=(first+1)%N;--count;}
  while(count && dominates(value,values[(first+count-1)%N]))--count;
  auto slot=(first+count)%N;values[slot]=value;stamps[slot]=clock++;++count;
  return values[first];
 }
};
}
