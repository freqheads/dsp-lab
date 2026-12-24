#include "allocation_test_attributes.hpp"
// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <vector>
using namespace dsp_lab::runtime;
static std::size_t allocations=0,checks=0,exact=0,transactions=0,narrowChecks=0;
static double maxDelta=0.,maxNarrowRelative=0.;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){++allocations;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
#ifndef TEST_PREPARED_PHASES
#define TEST_PREPARED_PHASES 1024
#endif
using Reader=FloatStoredSincReader<double,64,1024,TEST_PREPARED_PHASES>;
using Legacy=WindowedSincReader<double,64,1024>;
constexpr auto F=SincMixedPrecision::float32Fma;
constexpr auto V=SincMixedBackend::neon4,S=SincMixedBackend::portableFma;
static void require(bool condition,const char* message){++checks;if(!condition){std::fprintf(stderr,"FAIL %s\n",message);std::exit(2);}}
static bool same(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
static std::uint64_t state=0x7419abc01ULL;
static float noise(){state^=state<<13;state^=state>>7;state^=state<<17;return float(.3*(double(state>>11)/9007199254740992.-.5)+.001);}
template<SincMixedBackend Backend>
static void history(const Reader& r,const DelayLine<double>& d,const DelayLine<float>& f,std::size_t cap,double age){
 double a=123.,b=123.;bool ar=r.readHistoryWithPolicy<F,Backend>(d,cap,age,a);
 auto before=allocations;bool br=r.readHistoryWithPolicy<F,Backend>(f,cap,age,b);
 require(before==allocations,"read allocation");require(ar==br,"typed history status");
 require(same(a,b),"typed history exact against equal stored values");++exact;
}
template<SincMixedBackend Backend>
static void periodic(const Reader& r,const std::vector<double>& d,const std::vector<float>& f,double position){
 double a=123.,b=123.;bool ar=r.readPeriodicWithPolicy<F,Backend>(d.data(),d.size(),position,a);
 auto before=allocations;bool br=r.readPeriodicWithPolicy<F,Backend>(f.data(),f.size(),position,b);
 require(before==allocations,"periodic allocation");require(ar==br,"typed periodic status");
 require(same(a,b),"typed periodic exact against equal stored values");++exact;
}
static void fallback(const Reader& r,const Legacy& legacy,DelayLine<double>& d,DelayLine<float>& f,std::size_t cap,double age){
 double a=-987.,b=-987.;bool ar=legacy.readHistory(d,cap,age,a);
 bool br=r.readHistoryWithPolicy<F,V>(f,cap,age,b);
 require(ar==br&&same(a,b),"float exceptional fallback bit/status preservation");++transactions;
}
int main(){
 require(std::fegetround()==FE_TONEAREST,"RNE");
 auto reader=std::make_unique<Reader>();auto legacy=std::make_unique<Legacy>();
 for(bool nearest:{false,true})for(double cutoff:{1.,.63,.01}){
  auto interp=nearest?SincPhaseInterpolation::nearest:SincPhaseInterpolation::linear;
  require(reader->prepare(cutoff,interp)&&legacy->prepare(cutoff,interp),"prepare");
  for(std::size_t cap:{66u,67u,95u,128u,129u,257u}){
   DelayLine<double> d(0.);DelayLine<float> f(0.f);d.prepare(cap);f.prepare(cap);
   for(std::size_t k=0;k<cap;++k){float v=noise();d.write(double(v));f.write(v);}
   for(std::size_t cursor=0;cursor<cap;++cursor){
    const float v=noise();d.write(double(v));f.write(v);
    for(double frac:{0.,.00048828125,.123456789,.5,.9990234375,std::nextafter(1.,0.)}){
     history<S>(*reader,d,f,cap,32.+frac);history<V>(*reader,d,f,cap,32.+frac);
    }
    for(double age:{1.,2.,31.,double(cap-2)})
     require(same(d.read(age),f.readWithArithmetic<double>(age)),"double-coordinate promoted read");
   }
  }
  for(std::size_t n:{1u,2u,3u,7u,31u,63u,64u,65u,257u}){
   std::vector<float> f(n);std::vector<double>d(n);
   for(std::size_t k=0;k<n;++k){f[k]=noise();d[k]=double(f[k]);}
   for(double pos:{-1e8,-.5,0.,.5,1e8}){periodic<S>(*reader,d,f,pos);periodic<V>(*reader,d,f,pos);}
   if(n==257)for(std::size_t p=0;p<1024;++p)for(double fraction:{0.,.5})
    periodic<V>(*reader,d,f,40.+(double(p)+fraction)/1024.);
  }
 }
 require(reader->prepare(1.,SincPhaseInterpolation::linear)&&legacy->prepare(1.,SincPhaseInterpolation::linear),"reprepare");
 std::uint32_t snanBits=0x7f800001U;float snan;std::memcpy(&snan,&snanBits,sizeof(snan));
 const std::array<float,12> specials{{0.f,-0.f,std::numeric_limits<float>::denorm_min(),
  std::nextafter(std::numeric_limits<float>::min(),0.f),std::numeric_limits<float>::min(),
  std::numeric_limits<float>::max(),-std::numeric_limits<float>::max(),
  std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity(),
  std::numeric_limits<float>::quiet_NaN(),snan,1.e-30f}};
 for(float special:specials)for(std::size_t tap=0;tap<65;++tap){
  DelayLine<double>d(0.);DelayLine<float>f(0.f);d.prepare(129);f.prepare(129);
  const auto specialIndex=tap==64?std::size_t(0):128-tap;
  for(std::size_t k=0;k<129;++k){float v=k==specialIndex?special:.25f;d.write(double(v));f.write(v);}
  // Includes the otherwise-unseen youngest interpolation neighbor.
  if((tap<64&&(!std::isnormal(special)||std::abs(double(special))>double(std::numeric_limits<float>::max())/512.)) ||
      (tap==64&&!std::isfinite(special)))fallback(*reader,*legacy,d,f,129,32.125);
 }
 for(float special:specials)for(std::size_t tap=0;tap<64;++tap){
  std::vector<float>f(64,.25f);std::vector<double>d(64,.25);f[tap]=special;d[tap]=double(special);
  double a=-987.,b=-987.;bool ar=legacy->readPeriodic(d.data(),64,-.125,a);
  bool br=reader->readPeriodicWithPolicy<F,V>(f.data(),64,-.125,b);
  // Ordinary normal specials may use the approximate fast path.
  if(!std::isnormal(special)||std::abs(double(special))>double(std::numeric_limits<float>::max())/512.){
   require(ar==br&&same(a,b),"typed periodic exceptional fallback");++transactions;
  }
 }
 // Float storage is an explicit narrowing boundary. Refuse unsupported values
 // before mutation, including every nonzero underflow domain and nonfinite.
 for(double x:{0.,-0.,1.,-.123456789,1.e-30,1.e30,double(std::numeric_limits<float>::min()),double(std::numeric_limits<float>::max())}){
  float out=19.f;require(narrowFloatNormalOrZero(x,out),"valid narrow");
  const double error=std::abs(double(out)-x);require(error<=0x1p-24*std::abs(x),"RNE narrow error");
  if(x!=0.)maxNarrowRelative=std::max(maxNarrowRelative,error/std::abs(x));
  ++narrowChecks;
 }
 for(double x:{std::numeric_limits<double>::denorm_min(),double(std::numeric_limits<float>::denorm_min()),
  std::nextafter(double(std::numeric_limits<float>::min()),0.),1.e300,-1.e300,
  std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
  float out=19.f;require(!narrowFloatNormalOrZero(x,out)&&out==19.f,"invalid narrow transaction");++transactions;
 }
 // Stereo failure must not commit the first successful channel.
 DelayLine<float>left(0.f),right(0.f);left.prepare(128);right.prepare(129);
 for(std::size_t k=0;k<140;++k){left.write(.25f);right.write(-.25f);}
 std::array<double,2>out{123.,456.};
 require(reader->readHistoriesWithPolicy<F,V,2>({&left,&right},{128,129},40.125,out),"stereo distinct capacities");
 require(std::abs(out[0]+out[1])<1.e-6,"stereo phase");
 right.reset();right.write(std::numeric_limits<float>::infinity());out={123.,456.};
 require(!reader->readHistoriesWithPolicy<F,V,2>({&left,&right},{128,129},32.125,out),"stereo second fail");
 require(out[0]==123.&&out[1]==456.,"stereo failure output unchanged");++transactions;
 require(!reader->readHistoriesWithPolicy<F,V,2>({&left,nullptr},{128,129},32.125,out),"null history");
 require(out[0]==123.&&out[1]==456.,"null unchanged");++transactions;
 for(double age:{-1.,0.,31.,96.,1.e300,std::numeric_limits<double>::quiet_NaN()}){
  double value=91.;require(!reader->readHistoryWithPolicy<F,V>(left,128,age,value)&&value==91.,"invalid history geometry");
 }
 // Float-coordinate read would overflow on an otherwise harmless zero-fraction
 // neighbor difference. The explicit double arithmetic must preserve it.
 {DelayLine<float>f(0.f);DelayLine<double>d(0.);f.prepare(128);d.prepare(128);
  for(std::size_t k=0;k<128;++k){float v=k%2?std::numeric_limits<float>::max():-std::numeric_limits<float>::max();f.write(v);d.write(double(v));}
  for(double age:{1.,31.,65.,126.})require(same(d.read(age),f.readWithArithmetic<double>(age)),"promoted subtraction avoids float overflow");
  fallback(*reader,*legacy,d,f,128,40.125);
 }
 // Every source table sample is narrowed once rather than once per read;
 // compare complete reads with030's double-storage policy for ordinary data.
 for(bool zero:{false,true}){
  std::vector<double>original(257),promoted(257);std::vector<float>stored(257);
  for(std::size_t k=0;k<257;++k){double x=.2*std::sin(double(k)*.117)+.00123456789;
   if(zero&&k==64)x=0.;
   original[k]=x;
   require(narrowFloatNormalOrZero(x,stored[k]),"table narrow");
   promoted[k]=double(stored[k]);
   }
  for(std::size_t k=0;k<257;++k){double a=0.,b=0.;
   require(reader->readPeriodicWithPolicy<F,V>(original.data(),257,double(k)+.123,a),"original periodic");
   require(reader->readPeriodicWithPolicy<F,V>(stored.data(),257,double(k)+.123,b),"stored periodic");
   maxDelta=std::max(maxDelta,std::abs(a-b));
   if(!zero)require(same(a,b),"pre-narrowed periodic fast path exact to030");
   require(std::abs(a-b)<1.e-7,"table fallback raw diagnostic bound");
  }
 }
 // No processing allocation after preparation across many read/write/reset calls.
 auto allocated=allocations;
 for(std::size_t k=0;k<4096;++k){left.write(.25f);double value=0.;
  require(reader->readHistoryWithPolicy<F,V>(left,128,40.125,value),"allocation loop");
  if(k%1024==0)left.reset();}
 require(allocated==allocations,"no processing allocations");
 std::uint64_t fpcr=0;std::size_t ftzChecks=0;
#if defined(__aarch64__)
 __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
 for(std::uint64_t mode:{fpcr&~(std::uint64_t(1)<<24),fpcr|(std::uint64_t(1)<<24)}){
  __asm__ __volatile__("msr fpcr, %0" :: "r"(mode));
  for(float special:specials){
   DelayLine<float>f(0.f);DelayLine<double>d(0.);f.prepare(129);d.prepare(129);
   for(std::size_t k=0;k<129;++k){float v=k==127?special:.25f;f.write(v);d.write(double(v));}
   if(!std::isnormal(special)||std::abs(double(special))>double(std::numeric_limits<float>::max())/512.){
    fallback(*reader,*legacy,d,f,129,32.125);++ftzChecks;
   }
  }
  for(double x:{std::numeric_limits<double>::denorm_min(),double(std::numeric_limits<float>::denorm_min())}){
   float value=19.f;require(!narrowFloatNormalOrZero(x,value)&&value==19.f,"FTZ narrowing rejection");++ftzChecks;
  }
 }
 __asm__ __volatile__("msr fpcr, %0" :: "r"(fpcr));
#endif
 std::printf("{\"status\":\"passed\",\"checks\":%zu,\"exact_comparisons\":%zu,\"transactions\":%zu,\"narrow_checks\":%zu,\"max_narrow_relative\":%.17g,\"table_fallback_max_delta_from030\":%.17g,\"rounding_mode\":%d,\"fpcr\":%llu,\"ftz_checks\":%zu,\"timing\":false}\n",checks,exact,transactions,narrowChecks,maxNarrowRelative,maxDelta,std::fegetround(),(unsigned long long)fpcr,ftzChecks);
}

DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
