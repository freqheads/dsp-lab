#include "allocation_test_attributes.hpp"
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <dsp_lab/runtime_resampling_float.hpp>
#include <atomic>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
using namespace dsp_lab::runtime;
static bool track=false;static size_t allocations=0,checks=0,comparisons=0,fallbacks=0;static double peak=0.;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){if(track)++allocations;if(void* p=std::malloc(n))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void*p,std::size_t)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void*p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"line%d: %s\n",__LINE__,#x);std::abort();}}while(0)
using H=CertifiedDelayHistory<float>;using Cache=CachedChebyshevHistory<9,CachedChebyshevPrecision::float32Fma,CachedChebyshevBackend::neon>;using Pair=std::array<double,2>;
static std::uint64_t bits(double x){std::uint64_t v;std::memcpy(&v,&x,8);return v;}
int main(){
 auto raw=std::make_unique<std::array<H,2>>();for(auto&h:*raw)CHECK(h.prepare(160,8.f));
 Cache::Histories h{&(*raw)[0],&(*raw)[1]};auto ref=std::make_unique<WindowedSincReader<double>>();CHECK(ref->prepare(1.,SincPhaseInterpolation::linear));
 auto old=std::make_unique<FloatStoredSincReader<double,64,1024,256>>();CHECK(old->prepare(1.,SincPhaseInterpolation::linear));
 auto cache=std::make_unique<Cache>();CHECK(cache->prepare(h,8.f,*ref));
 auto checked=[&](double age,Pair& out){Pair n{};for(size_t c=0;c<2;++c)if(!old->readHistory(h[c]->underlying(),160,age,n[c]))return false;out=n;return true;};
 auto read=[&](double age,Pair& out){if(cache->tryRead(h,age,out))return true;++fallbacks;return checked(age,out);};
 auto push=[&](float a,float b){CHECK((*raw)[0].write(a));CHECK((*raw)[1].write(b));return cache->pushAfterWrite(h);};
 Pair guard{123.25,-77.5},out=guard;CHECK(!cache->tryRead(h,64.5,out)&&out==guard);
 std::uint32_t rng=0x12345678;auto noise=[&](){rng=1664525*rng+1013904223;return float(double(int(rng>>8)-8388608)/1048576.);};
 track=true;
 for(size_t sample=0;sample<400;++sample)CHECK(push(noise(),noise()));
 for(size_t centre=32;centre<=126;++centre){
  for(size_t phase=0;phase<2048;++phase){
   const double age=double(centre)+double(phase)/2048.;Pair a{},b{};CHECK(cache->tryRead(h,age,a));CHECK(checked(age,b));
   for(size_t c=0;c<2;++c){const double e=std::abs(a[c]-b[c]);peak=std::max(peak,e);CHECK(e<1.263733e-5+1.e-10);++comparisons;}
  }
 }
 // Integer boundary orientation at every physical ring seam.
 for(size_t j=0;j<400;++j){CHECK(push(noise(),noise()));for(double age:{32.,32.999999999,33.,63.999999999,64.,126.999999999}){
  Pair a{},b{};CHECK(cache->tryRead(h,age,a));CHECK(checked(age,b));for(size_t c=0;c<2;++c){CHECK(std::abs(a[c]-b[c])<1.263733e-5+1.e-10);++comparisons;}}
 }
 // Invalid geometry/owners preserves caller outputs.
 for(double age:{-1.,0.,31.9999,127.,160.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){out=guard;CHECK(!cache->tryRead(h,age,out));CHECK(out==guard);}
 auto swapped=h;std::swap(swapped[0],swapped[1]);out=guard;CHECK(!cache->tryRead(swapped,64.,out)&&out==guard);
 // A missed push makes every cache read fail immediately. The next pushed
 // frame is independently valid; old support remains invalid until republished.
 CHECK((*raw)[0].write(.25f));CHECK((*raw)[1].write(-.75f));out=guard;CHECK(!cache->tryRead(h,64.,out)&&out==guard);
 Pair a{},b{};CHECK(read(64.,a)==checked(64.,b));for(size_t c=0;c<2;++c)CHECK(bits(a[c])==bits(b[c]));
 CHECK(push(.5f,-.5f));CHECK(cache->tryRead(h,32.5,out));out=guard;CHECK(!cache->tryRead(h,64.,out)&&out==guard);
 // Raw reset alone is a discontinuity, even if incorrectly followed by a
 // cache push without a write: revision metadata invalidates all older frames.
 for(auto&r:*raw)CHECK(r.reset());
 out=guard;
 CHECK(!cache->tryRead(h,32.,out)&&out==guard);
 CHECK(cache->pushAfterWrite(h));
 out=guard;CHECK(!cache->tryRead(h,64.,out)&&out==guard);CHECK(cache->reset(h));
 for(size_t j=0;j<400;++j)CHECK(push(float(j%7)*.125f,0.f));
 for(double age:{32.,33.125,64.5,126.75}){CHECK(cache->tryRead(h,age,a));CHECK(checked(age,b));CHECK(a[1]==0.&&b[1]==0.);for(size_t c=0;c<2;++c)CHECK(std::abs(a[c]-b[c])<1.263733e-5+1.e-10);}
 // Unsafe values retain their bits in the sole raw owner. Cache misses route
 // through the original whole64 reader, with identical status/output behavior.
 const float bads[]={std::numeric_limits<float>::denorm_min(),-std::numeric_limits<float>::denorm_min(),std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity(),9.f};
 for(float bad:bads){
  for(auto&r:*raw)CHECK(r.reset());
  CHECK(cache->reset(h));
  for(size_t j=0;j<200;++j)CHECK(push(.25f,-.5f));
  CHECK(!push(bad,.5f));out=guard;CHECK(!cache->tryRead(h,64.5,out)&&out==guard);
  for(double age:{32.,32.5,64.,64.5,126.5}){Pair x=guard,y=guard;bool sx=read(age,x),sy=checked(age,y);CHECK(sx==sy);for(size_t c=0;c<2;++c)CHECK(bits(x[c])==bits(y[c]));}
 }
 // Prospective float32 normal-domain guard: never quantize raw audio.
 // Quiet normal samples make the cache miss; exact original results survive.
 for(float quiet:{0x1p-41f,-0x1p-41f,0x1p-80f,0x1p-126f}){
  for(auto&r:*raw)CHECK(r.reset());
  CHECK(cache->reset(h));
  for(size_t j=0;j<200;++j){CHECK((*raw)[0].write(quiet));CHECK((*raw)[1].write(-quiet));CHECK(!cache->pushAfterWrite(h));}
  out=guard;CHECK(!cache->tryRead(h,64.5,out)&&out==guard);
  Pair x=guard,y=guard;CHECK(read(64.5,x)==checked(64.5,y));
  for(size_t c=0;c<2;++c)CHECK(bits(x[c])==bits(y[c]));
 }
 // A quiet frame eventually leaves the64-sample FIR support. No stale frame
 // can become eligible earlier; zero-only tails remain cacheable and exact.
 for(auto&r:*raw)CHECK(r.reset());
 CHECK(cache->reset(h));
 for(size_t j=0;j<200;++j)CHECK(push(0.f,0.f));
 CHECK(cache->tryRead(h,64.5,out));CHECK(out[0]==0.&&out[1]==0.);
 CHECK(!push(0x1p-41f,0.f));
 for(size_t j=0;j<63;++j)CHECK(!push(.25f,-.5f));
 CHECK(push(.25f,-.5f));CHECK(cache->tryRead(h,32.5,out));
 // Exact lower eligible input magnitude does not underflow, including FZ.
 for(auto&r:*raw)CHECK(r.reset());
 CHECK(cache->reset(h));
 for(size_t j=0;j<200;++j)CHECK(push(0x1p-40f,-0x1p-40f));
 CHECK(cache->tryRead(h,64.5,a));CHECK(checked(64.5,b));
 for(size_t c=0;c<2;++c)CHECK(std::abs(a[c]-b[c])<0x1p-55);
 // Borrow-blocked writes do not publish new epochs or stale cache data.
 for(auto&r:*raw)CHECK(r.reset());
 CHECK(cache->reset(h));
 for(size_t j=0;j<200;++j)CHECK(push(.25f,-.5f));
 {H::ReadBorrow borrow;CHECK(h[0]->borrow(borrow));CHECK(!(*raw)[0].write(.5f));CHECK((*raw)[1].write(.5f));CHECK(cache->pushAfterWrite(h));}
 out=guard;CHECK(!cache->tryRead(h,64.5,out)&&out==guard);
#if defined(__aarch64__)
 // ARM FZ bit changes cannot turn unsafe subnormal raw samples into certified
 // ones. The double path remains within its declared normal-or-zero domain.
 std::uint64_t saved;asm volatile("mrs %0, fpcr":"=r"(saved));
 for(std::uint64_t fpcr:{saved&~(std::uint64_t(1)<<24),saved|(std::uint64_t(1)<<24)}){
  asm volatile("msr fpcr, %0"::"r"(fpcr));
  for(auto&r:*raw)CHECK(r.reset());CHECK(cache->reset(h));for(size_t j=0;j<200;++j)CHECK(push(.125f,-.25f));CHECK(cache->tryRead(h,64.75,out));
  for(auto&r:*raw)CHECK(r.reset());CHECK(cache->reset(h));
  for(size_t j=0;j<200;++j)CHECK(push(0x1p-40f,-0x1p-40f));
  CHECK(cache->tryRead(h,64.75,out));CHECK(out[0]!=0.&&out[1]!=0.);
  CHECK(!push(0x1p-41f,0.f));out=guard;CHECK(!cache->tryRead(h,32.75,out)&&out==guard);
  CHECK(!push(std::numeric_limits<float>::denorm_min(),0.f));out=guard;CHECK(!cache->tryRead(h,64.75,out)&&out==guard);
 }
 asm volatile("msr fpcr, %0"::"r"(saved));
#endif
 track=false;CHECK(allocations==0);
 std::printf("{\"pass\":true,\"checks\":%zu,\"comparisons\":%zu,\"max_abs_error\":%.17g,\"fallbacks\":%zu,\"processing_allocations\":%zu,\"derived_bytes_capacity160\":%zu}\n",checks,comparisons,peak,fallbacks,allocations,cache->derivedBytes());
}
