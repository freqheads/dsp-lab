#include "allocation_test_attributes.hpp"
// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <utility>
namespace rt=dsp_lab::runtime;
static std::size_t allocations=0,failAt=0,checks=0;
static bool fail=false;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){if(fail&&allocations++==failAt)throw std::bad_alloc();if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p)noexcept{::operator delete(p);}
static void check(bool b){++checks;if(!b)std::abort();}
static bool same(double a,double b){return std::memcmp(&a,&b,8)==0;}
template<class Tracker>void compare(const Tracker& a,const Tracker& b){
 auto x=a.result(),y=b.result();check(x.ready==y.ready&&x.voiced==y.voiced&&x.updated==y.updated&&x.samplesSeen==y.samplesSeen&&x.estimateSample==y.estimateSample);
 check(same(x.frequencyHz,y.frequencyHz)&&same(x.periodSamples,y.periodSamples)&&same(x.confidence,y.confidence)&&same(x.rms,y.rms));
 check(a.requiredHistorySamples()==b.requiredHistorySamples());
 for(std::size_t lag=0;lag<=a.maximumLag()+2;++lag){check(same(a.differenceAtLag(lag),b.differenceAtLag(lag)));check(same(a.normalizedDifferenceAtLag(lag),b.normalizedDifferenceAtLag(lag)));}
}
template<rt::RollingYinLagUpdate Schedule>void test(){
 using Tracker=rt::NeumaierRollingYin<rt::RollingYinBackend::neon4,Schedule>;
 rt::RollingYinConfig config;config.sampleRate=8000.;config.minHz=125.;config.maxHz=1000.;config.windowSamples=31;config.estimateCadence=29;
 for(std::size_t failure=0;failure<4;++failure){
  Tracker a,b;a.prepare(config);b.prepare(config);
  for(unsigned n=0;n<1001;++n){const double x=.25*std::sin(.13*n);a.push(x);b.push(x);}compare(a,b);
  auto other=config;other.windowSamples=67;failAt=failure;allocations=0;fail=true;bool caught=false;
  try{a.prepare(other);}catch(const std::bad_alloc&){caught=true;}fail=false;check(caught);compare(a,b);
  for(unsigned n=0;n<1024;++n){const double x=.25*std::cos(.113*n);a.push(x);b.push(x);compare(a,b);}
  Tracker moved(std::move(a));compare(moved,b);check(!a.prepared());a.push(.1);check(!a.result().ready);a=std::move(moved);compare(a,b);
  Tracker* self=&a;a=std::move(*self);compare(a,b);
  const auto before=a.result();a.flushPendingLagSums();const auto after=a.result();
  check(before.estimateSample==after.estimateSample&&before.samplesSeen==after.samplesSeen&&before.updated==after.updated);compare(a,b);
 }
}
int main(){test<rt::RollingYinLagUpdate::eager>();test<rt::RollingYinLagUpdate::deferred8>();std::printf("{\"pass\":true,\"checks\":%zu,\"prepare_allocation_failures\":8}\n",checks);}

DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p, std::size_t) noexcept { ::operator delete[](p); }
