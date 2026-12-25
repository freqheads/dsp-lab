// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_exact_unary_cache.hpp>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <type_traits>
#include <vector>
using dsp_lab::runtime::ExactUnaryCache;
static unsigned assertions=0;
static void check(bool ok,const char* message){++assertions;if(!ok){std::cerr<<message<<'\n';std::exit(1);}}
template<class T>using Bits=std::conditional_t<std::is_same_v<T,float>,std::uint32_t,std::uint64_t>;
template<class T>Bits<T> bits(T x){Bits<T> r;std::memcpy(&r,&x,sizeof(r));return r;}
template<class T>T value(Bits<T> x){T r;std::memcpy(&r,&x,sizeof(r));return r;}
template<class T>void contracts(){
 ExactUnaryCache<T> cache;unsigned calls=0;
 auto identity=[&](T x)noexcept->T{++calls;return x;};
 check(!cache.hasValue(),"cold owner valid");
 check(bits(cache.evaluate(T(1),identity))==bits(T(1))&&calls==1&&cache.hasValue(),"first miss");
 check(bits(cache.evaluate(T(1),identity))==bits(T(1))&&calls==1,"repeat hit");
 const T adjacent=std::nextafter(T(1),T(2));cache.evaluate(adjacent,identity);check(calls==2,"adjacent key collapsed");
 cache.evaluate(T(1),identity);check(calls==3,"more than one entry retained");
 cache.reset();check(!cache.hasValue(),"reset valid");
 const T minusZero=std::copysign(T(0),T(-1));
 check(bits(cache.evaluate(T(0),identity))==bits(T(0)),"positive zero value");
 const unsigned beforeZero=calls;
 check(bits(cache.evaluate(minusZero,identity))==bits(minusZero)&&calls==beforeZero+1,"signed zero key lost");
 check(bits(cache.evaluate(minusZero,identity))==bits(minusZero)&&calls==beforeZero+1,"negative zero hit");
 cache.invalidate();check(!cache.hasValue(),"invalidate valid");cache.evaluate(minusZero,identity);check(calls==beforeZero+2,"invalidate did not miss");
 ExactUnaryCache<T> copied=cache;const unsigned beforeCopy=calls;copied.evaluate(minusZero,identity);check(calls==beforeCopy,"same-context copy lost entry");
 const Bits<T> exponent=std::is_same_v<T,float>?Bits<T>(0x7f800000u):Bits<T>(0x7ff0000000000000ull);
 const Bits<T> sign=std::is_same_v<T,float>?Bits<T>(0x80000000u):Bits<T>(0x8000000000000000ull);
 const Bits<T> quiet=std::is_same_v<T,float>?Bits<T>(0x00400000u):Bits<T>(0x0008000000000000ull);
 const std::array<Bits<T>,6> nonfinite={exponent,exponent|sign,exponent|quiet|Bits<T>(7),exponent|sign|quiet|Bits<T>(7),exponent|Bits<T>(7),exponent|sign|Bits<T>(7)};
 for(const auto pattern:nonfinite){
  cache.evaluate(T(2),identity);check(cache.hasValue(),"finite seed missing");
  bool cleanAtEntry=true;unsigned localCalls=0;
  auto consume=[&](T x)noexcept->T{++localCalls;cleanAtEntry=cleanAtEntry&&!(std::fetestexcept(FE_INVALID)&FE_INVALID);check(bits(x)==pattern,"nonfinite argument changed before unary");return T(3);};
  std::feclearexcept(FE_ALL_EXCEPT);
  check(bits(cache.evaluate(value<T>(pattern),consume))==bits(T(3)),"nonfinite argument ordinary result changed");
  check(!cache.hasValue()&&localCalls==1&&cleanAtEntry,"nonfinite input cached or pre-call INVALID");
  cache.evaluate(value<T>(pattern),consume);check(!cache.hasValue()&&localCalls==2,"nonfinite input hit");
  unsigned outputCalls=0;
  auto produce=[&](T)noexcept->T{++outputCalls;return value<T>(pattern);};
  check(bits(cache.evaluate(T(4),produce))==pattern&&!cache.hasValue(),"nonfinite output changed/cached");
  check(bits(cache.evaluate(T(4),produce))==pattern&&outputCalls==2&&!cache.hasValue(),"nonfinite output hit");
 }
 // Function/context changes are supported only after explicit invalidation.
 T scale=T(2);unsigned scaleCalls=0;auto scaled=[&](T x)noexcept->T{++scaleCalls;return x*scale;};
 cache.reset();check(bits(cache.evaluate(T(2),scaled))==bits(T(4)),"context first");
 scale=T(3);cache.invalidate();check(bits(cache.evaluate(T(2),scaled))==bits(T(6))&&scaleCalls==2,"explicit context invalidation");
 const std::array<T,8> finite={std::numeric_limits<T>::min(),std::numeric_limits<T>::denorm_min(),std::numeric_limits<T>::max(),std::numeric_limits<T>::lowest(),T(0),minusZero,T(1),std::nextafter(T(0),T(-1))};
 cache.reset();
 for(T x:finite){check(bits(cache.evaluate(x,identity))==bits(x),"finite identity bits");const unsigned n=calls;check(bits(cache.evaluate(x,identity))==bits(x)&&calls==n,"finite identity hit");}
}
template<class T>std::pair<std::uint64_t,std::uint64_t> exp2Controls(){
 ExactUnaryCache<T> cache;unsigned misses=0;std::uint64_t hash=1469598103934665603ull;
 auto transform=[&](T argument)noexcept->T{++misses;return std::exp2(argument);};
 auto run=[&](T x){const T expected=std::exp2(x);const T actual=cache.evaluate(x,transform);check(bits(actual)==bits(expected),"exp2 value differs");hash^=std::uint64_t(bits(actual));hash*=1099511628211ull;};
 // Unfitted reference is the exact supplied expression, including extremes.
 for(int i=-3072;i<=3072;++i){const T x=T(i)/T(1024);run(x);run(x);run(x);}
 for(T x:{T(-1074),T(-1022),T(-149),T(-126),T(127),T(1023),T(1024),std::numeric_limits<T>::denorm_min(),-std::numeric_limits<T>::denorm_min()}){cache.invalidate();run(x);run(x);}
 const auto canonicalHash=hash;
 // A slow-to-settle controller followed by stable holds and abrupt changes.
 T smooth=T(0);for(int target:{-12,12,0,7,-3,12})for(int n=0;n<2048;++n){smooth+=(T(target)-smooth)*T(.086);run(smooth/T(12));if(n%31==0)run(smooth/T(12));}
 cache.reset();misses=0;for(int i=0;i<4096;++i)run(T(.5));check(misses==1,"stable control not cached");
 return {canonicalHash,hash};
}
int main(){
 const int originalRound=std::fegetround();check(std::fesetround(FE_TONEAREST)==0,"RNE unavailable");
#if defined(__aarch64__) && (defined(__GNUC__)||defined(__clang__))
 std::uint64_t original;__asm__ __volatile__("mrs %0, fpcr":"=r"(original));
 const int modes=2;
#else
 const int modes=1;
#endif
 for(int fz=0;fz<modes;++fz){
#if defined(__aarch64__) && (defined(__GNUC__)||defined(__clang__))
  const std::uint64_t mode=(original&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);
  __asm__ __volatile__("msr fpcr, %0"::"r"(mode):"memory");
#endif
#if defined(__aarch64__) && (defined(__GNUC__)||defined(__clang__))
  std::uint64_t observed;__asm__ __volatile__("mrs %0, fpcr":"=r"(observed));
  check(((observed>>24)&1)==std::uint64_t(fz),"FZ setting unavailable");
#endif
  check(std::fegetround()==FE_TONEAREST,"mode not RNE");
  contracts<float>();contracts<double>();const auto a=exp2Controls<float>(),b=exp2Controls<double>();
  std::cout<<"FZ "<<fz<<" canonicalFloat "<<std::hex<<a.first<<" canonicalDouble "<<b.first<<" controlsFloat "<<a.second<<" controlsDouble "<<b.second<<std::dec<<'\n';
#if defined(__aarch64__) && (defined(__GNUC__)||defined(__clang__))
  __asm__ __volatile__("msr fpcr, %0"::"r"(original):"memory");
#endif
 }
 check(std::fesetround(originalRound)==0,"restore rounding");
 std::cout<<"Exact unary cache contracts passed "<<assertions<<" checks; sizeof float "<<sizeof(ExactUnaryCache<float>)<<" double "<<sizeof(ExactUnaryCache<double>)<<'\n';
}
