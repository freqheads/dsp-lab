#include "allocation_test_attributes.hpp"
// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cfenv>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <vector>
using namespace dsp_lab::runtime;
static std::size_t allocations=0,checks=0,comparisons=0,exact=0,transactions=0,ftzChecks=0;
static double maxDeltaChecked=0.,maxDeltaLegacy=0.;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){++allocations;if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p)noexcept{::operator delete(p);}
using Reader=FloatStoredSincReader<double,64,1024,256>;
using History=CertifiedDelayHistory<float>;
constexpr auto F=SincMixedPrecision::float32Fma;
constexpr auto V=SincMixedBackend::neon4,S=SincMixedBackend::portableFma;
static void checkAt(bool yes,int line){++checks;if(!yes){std::fprintf(stderr,"FAIL line%d check%zu\n",line,checks);std::abort();}}
#define check(c) checkAt((c),__LINE__)
static bool same(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
static std::uint32_t bits(float f){std::uint32_t b;std::memcpy(&b,&f,4);return b;}
static float value(std::uint32_t b){float f;std::memcpy(&f,&b,4);return f;}
static bool eligible(float f){auto b=bits(f)&0x7fffffffU;return b==0||(b>=0x00800000U&&b<=0x41000000U);}
static std::uint64_t rng=0x4001abcd77ULL;
static float sample(){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return float(.01+double(rng%100000)/12500.);}
template<SincMixedBackend Backend>
static void compare(const Reader& r,const History& a,const History& b,double age,bool mustExact){
 std::array<double,2>x{123.,456.},y=x,z=x;const auto prior=x;
 const std::array<const History*,2>h{&a,&b};
 const std::array<const DelayLine<float>*,2>d{&a.underlying(),&b.underlying()};
 const std::array<std::size_t,2>n{a.capacity(),b.capacity()};
 const auto before=allocations;
 const bool ok=r.readCertifiedFloatHistoriesWithPolicy<F,Backend,2>(h,age,x);
 check(before==allocations);
 const bool expected=r.readHistoriesWithPolicy<F,Backend,2>(d,n,age,y);
 check(ok==expected);
 for(std::size_t c=0;c<2;++c){
  if(!ok)check(same(x[c],prior[c]));
  else{check(std::isfinite(x[c]));maxDeltaChecked=std::max(maxDeltaChecked,std::abs(x[c]-y[c]));
   if(mustExact){check(same(x[c],y[c]));++exact;}
   check(r.readHistory(*d[c],n[c],age,z[c]));
   maxDeltaLegacy=std::max(maxDeltaLegacy,std::abs(x[c]-z[c]));
   // Loose analytical guard: <=576 operations, |weight|<=2,
   // 64 samples bounded by8; reference double roundoff negligible here.
   constexpr double u=0x1p-24,gamma576=576*u/(1-576*u);
   check(std::abs(x[c]-z[c])<=2*gamma576*64*8);
  }
 }
 check(a.activeBorrows()==0&&b.activeBorrows()==0);++comparisons;
}
int main(){
 check(std::fegetround()==FE_TONEAREST);
 auto r=std::make_unique<Reader>();
 const std::array<float,16> specials{0.f,-0.f,value(1),value(0x007fffffU),value(0x00800000U),8.f,-8.f,
  std::nextafter(8.f,9.f),-9.f,std::numeric_limits<float>::max(),
  std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity(),
  value(0x7fc00123U),value(0x7f800123U),.25f,1.e-30f};
 // O(1) certificate exactly tracks every overwritten slot, including zero and
 // all IEEE exceptional classes, with the sole DelayLine storing original bits.
 for(std::size_t n:{4u,5u,66u,129u}){
  History h;check(h.prepare(n,8.f));std::vector<float>slots(n,0.f);std::size_t pos=0;
  for(std::size_t k=0;k<1000;++k){float f=specials[k%specials.size()];check(h.write(f));slots[pos]=f;if(++pos==n)pos=0;
   std::size_t unsafe=0;for(float x:slots)unsafe+=!eligible(x);
   check(h.unsafeSlotCount()==unsafe);check(h.certified()==(unsafe==0));
   History::ReadBorrow borrow;check(h.borrow(borrow));History::ReadBorrow::RawWindow win;
   check(borrow.rawIntegralWindow(1,n-2,win));DelayLine<float>::ReverseSpan span;
   std::size_t age=1;while(win.readNextSpan(span))for(std::size_t i=span.size;i;--i,++age){
    const auto index=pos>=age?pos-age:n-(age-pos);check(bits(span.data[i-1])==bits(slots[index]));}
   check(age==n-1);
  }
  check(h.reset()&&h.certified()&&h.unsafeSlotCount()==0);
 }
 for(auto interp:{SincPhaseInterpolation::linear,SincPhaseInterpolation::nearest})for(double cutoff:{1.,.63,.01}){
  check(r->prepare(cutoff,interp));
  for(std::size_t cap:{66u,67u,95u,128u,129u,257u}){
   History a,b;check(a.prepare(cap,8.f));check(b.prepare(cap+3,8.f));
   for(std::size_t n=0;n<cap+3;++n){check(a.write(sample()));check(b.write(-sample()));}
   for(std::size_t cursor=0;cursor<cap;++cursor){
    check(a.write(sample()));check(b.write(-sample()));
    for(double fraction:{0.,.00048828125,.123456789,.5,.9990234375,std::nextafter(1.,0.)}){
     compare<S>(*r,a,b,32.+fraction,true);compare<V>(*r,a,b,32.+fraction,true);
    }
   }
   // Zeros newly qualify; these may differ from037's all-double fallback.
   for(std::size_t n=0;n<cap+3;++n){check(a.write(n%7?sample():-0.f));check(b.write(n%11?-sample():0.f));}
   for(double fraction:{0.,.125,.5,.999999}){compare<S>(*r,a,b,32.+fraction,false);compare<V>(*r,a,b,32.+fraction,false);}
   check(a.reset());check(b.reset());compare<V>(*r,a,b,32.125,true);
   for(double age:{-1.,0.,31.,double(cap-33),1.e300,std::numeric_limits<double>::quiet_NaN()})compare<V>(*r,a,b,age,true);
  }
 }
 // Every phase interval/midpoint with newly admitted zero samples.
 for(auto interp:{SincPhaseInterpolation::linear,SincPhaseInterpolation::nearest}){
  check(r->prepare(1.,interp));History x,y;check(x.prepare(129,8.f)&&y.prepare(131,8.f));
  for(unsigned k=0;k<131;++k){check(x.write(k%5?(k%2?8.f:-8.f):-0.f));check(y.write(k%3?.25f:0.f));}
  for(unsigned k=0;k<1024;++k)for(double fraction:{0.,.5}){
   compare<V>(*r,x,y,32.+(double(k)+fraction)/1024.,false);
   compare<S>(*r,x,y,32.+(double(k)+fraction)/1024.,false);
  }
 }
 check(r->prepare(1.,SincPhaseInterpolation::linear));
 // Every unsafe stored value (including the interpolation-only neighbor) must
 // select the untouched037 checked reader, preserving exact status/output.
 History a,b;check(a.prepare(129,8.f));check(b.prepare(131,8.f));
 for(float fault:specials)if(!eligible(fault))for(std::size_t location=0;location<129;++location){
  check(a.reset()&&b.reset());for(std::size_t n=0;n<131;++n){check(a.write(.25f));check(b.write(-.125f));}
  for(std::size_t n=0;n<129;++n)check(a.write(n==location?fault:.25f));
  check(!a.certified());compare<V>(*r,a,b,32.125,true);compare<S>(*r,a,b,50.125,true);++transactions;
 }
 // Rejected certificate fallback preserves existing FP/errno behavior as
 // well as output/status; evaluate each call from the same cleared state.
 for(float fault:specials)if(!eligible(fault)){
  check(a.reset()&&b.reset());for(unsigned k=0;k<131;++k){check(a.write(.25f));check(b.write(-.125f));}
  check(a.write(fault));std::array<double,2>x{123.,456.},y=x;
  std::feclearexcept(FE_ALL_EXCEPT);errno=EDOM;
  const bool checked=r->readHistoriesWithPolicy<F,V,2>({&a.underlying(),&b.underlying()},{129,131},32.125,x);
  const int flags=std::fetestexcept(FE_ALL_EXCEPT),savedErrno=errno;
  std::feclearexcept(FE_ALL_EXCEPT);errno=EDOM;
  const bool certified=r->readCertifiedFloatHistoriesWithPolicy<F,V,2>(std::array<const History*,2>{&a,&b},32.125,y);
  const int certFlags=std::fetestexcept(FE_ALL_EXCEPT),certErrno=errno;
  check(checked==certified&&same(x[0],y[0])&&same(x[1],y[1]));
  check(flags==certFlags&&savedErrno==certErrno);++transactions;
 }
 // Wider declared domains also use the checked reader even when current data
 // are small. Null/unprepared or invalid geometry preserve all output fields.
 History wide,unprepared;check(wide.prepare(129,std::numeric_limits<float>::max()/2));
 for(int k=0;k<129;++k)check(wide.write(.25f));
 compare<V>(*r,wide,b,32.125,true);
 std::array<double,2>out{123.,456.};
 check((!r->readCertifiedFloatHistoriesWithPolicy<F,V,2>(std::array<const History*,2>{&a,nullptr},40.,out)));
 check(out[0]==123.&&out[1]==456.);
 check((!r->readCertifiedFloatHistoriesWithPolicy<F,V,2>(std::array<const History*,2>{&a,&unprepared},40.,out)));
 check(out[0]==123.&&out[1]==456.);
 check(a.reset());for(int k=0;k<129;++k)check(a.write(.25f));
 // Borrow generation prevents release/reuse from resurrecting old raw windows.
 History::ReadBorrow token;check(a.borrow(token));History::ReadBorrow::RawWindow window;
 check(token.rawIntegralWindow(1,64,window));check(!a.write(.5f));check(!a.reset());check(!a.prepare(128,8.f));
 token.release();check(a.borrow(token));DelayLine<float>::ReverseSpan span{nullptr,77};
 check(!window.readNextSpan(span)&&span.data==nullptr&&span.size==77);token.release();
 check(a.borrow(token));check(token.rawIntegralWindow(1,64,window));token.release();check(a.write(.5f));
 check(a.borrow(token));check(!window.readNextSpan(span)&&span.data==nullptr&&span.size==77);token.release();
 CertifiedDelayHistory<float,std::uint8_t>small;check(small.prepare(66,8.f));
 for(unsigned k=1;k<255;++k)check(small.write(.25f));
 check(small.epoch()==255);
 check(!small.write(1.f)&&!small.reset()&&!small.prepare(128,8.f));
 double one=0.;check((r->readCertifiedFloatHistoryWithPolicy<F,V>(small,32.125,one)));
 CertifiedDelayHistory<float,std::uint8_t>::ReadBorrow shortToken;
 for(unsigned k=0;k<255;++k){check(small.borrow(shortToken));shortToken.release();}
 check(!small.borrow(shortToken));
 // Processing allocation and successful zero admission/reset behavior.
 const auto before=allocations;
 for(unsigned k=0;k<4096;++k){check(a.write(k%7?.25f:-0.f));
  check((r->readCertifiedFloatHistoryWithPolicy<F,V>(a,40.125,one)));
  check(a.certified());if(k%128==0)check(a.reset());}
 check(before==allocations);
#if defined(__aarch64__)
 std::uint64_t fpcr;__asm__ __volatile__("mrs %0, fpcr":"=r"(fpcr));
 for(std::uint64_t mode:{fpcr&~(std::uint64_t(1)<<24),fpcr|(std::uint64_t(1)<<24)}){
  __asm__ __volatile__("msr fpcr, %0"::"r"(mode));
  for(float fault:specials){check(a.reset());check(a.write(fault));check(a.certified()==eligible(fault));++ftzChecks;}
  for(float fault:{value(1),value(0x007fffffU),value(0x7f800123U)}){
   check(a.reset()&&b.reset());for(int k=0;k<131;++k){check(a.write(.25f));check(b.write(-.25f));}
   check(a.write(fault));compare<V>(*r,a,b,32.125,true);++ftzChecks;}
 }
 __asm__ __volatile__("msr fpcr, %0"::"r"(fpcr));
#endif
 std::printf("{\"status\":\"passed\",\"checks\":%zu,\"comparisons\":%zu,\"exact_checked_comparisons\":%zu,\"unsafe_transactions\":%zu,\"ftz_checks\":%zu,\"max_abs_delta_from_checked037\":%.17g,\"max_abs_delta_from_double_legacy\":%.17g,\"no_processing_allocation\":true,\"timing\":false}\n",checks,comparisons,exact,transactions,ftzChecks,maxDeltaChecked,maxDeltaLegacy);
}

DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p, std::size_t) noexcept { ::operator delete[](p); }
