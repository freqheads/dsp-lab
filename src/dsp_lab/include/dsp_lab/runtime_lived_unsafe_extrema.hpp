#pragma once
#include <dsp_lab/runtime_monotonic_window.hpp>
#include <array>
#include <algorithm>
#include <cstdint>
namespace dsp_lab::runtime {
// Explicit caller-certified lifetime: witness at t remains valid for N frames.
// Only valid when caller's decision is monotone under max increase/min decrease.
template<class A,class B,std::size_t N> class LivedUnsafeExtrema {
 static_assert(N>0);
 struct Pair {A high;B low;};
 std::array<Pair,N> ring{};
 MonotonicWindow<A,N> maxima;
 MonotonicWindow<B,N,std::less_equal<B>> minima;
 std::size_t write=0,used=0,finiteRun=0;
 std::uint64_t clock=0,unsafeEnd=0;
 bool dirty=false;
 void remember(A a,B b){ring[write]={a,b};write=(write+1)%N;used=std::min(N,used+1);++clock;}
 void flush(){if(!dirty)return;maxima.reset();minima.reset();const auto count=std::min(used,N-1),first=(write+N-count)%N;for(std::size_t i=0;i<count;++i){auto p=ring[(first+i)%N];maxima.push(p.high);minima.push(p.low);++queuePushes;}dirty=false;++rebuilds;}
 public:
 struct Result {bool forcedNegative;A high;B low;};
 std::uint64_t elisions=0,rebuilds=0,queuePushes=0,certified=0;
 void reset(){write=used=finiteRun=0;clock=unsafeEnd=0;dirty=false;maxima.reset();minima.reset();elisions=rebuilds=queuePushes=certified=0;}
 Result push(A a,B b,bool witness,bool finite){
  if(!finite){unsafeEnd=0;finiteRun=0;}
  else finiteRun=std::min(N,finiteRun+1);
  // A fully finite trailing window is required before deferred operation.
  if(witness&&finiteRun>=N)unsafeEnd=clock+N;
  if(finiteRun>=N&&clock<unsafeEnd){remember(a,b);dirty=true;++elisions;return {true,A{},B{}};}
  flush();const A high=maxima.push(a);const B low=minima.push(b);++queuePushes;remember(a,b);return {false,high,low};
 }
 // Caller has independently certified current classification from complete input.
 // This updates observation chronology even if committed audio history lags.
 // Requires finite ordered operands and no outstanding nonfinite history.
 bool appendCertified(A a,B b){if(finiteRun<N)return false;remember(a,b);dirty=true;++certified;return true;}
};
}
