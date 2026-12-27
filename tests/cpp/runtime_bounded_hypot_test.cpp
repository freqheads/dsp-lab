// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_bounded_hypot.hpp>
#include <new>
#include <algorithm>
#include <array>
#include <cfenv>
#include <complex>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <vector>
static bool allocationScope=false;
static std::uint64_t allocations=0,frees=0;
void* operator new(std::size_t n){if(allocationScope)++allocations;if(void*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void*p)noexcept{if(allocationScope&&p)++frees;std::free(p);}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete[](void*p)noexcept{::operator delete(p);}
void operator delete(void*p,std::size_t)noexcept{::operator delete(p);}
void operator delete[](void*p,std::size_t)noexcept{::operator delete(p);}
namespace ex=dsp_lab::runtime::experimental;
using ex::bounded_hypot_detail::bits;
struct Pair{double x,y;};
struct Record{std::uint64_t x,y,result,reference;bool fast;int fz;};
static std::uint64_t checks=0,failures=0,maxUlp=0,fastCalls=0,fallbackCalls=0;
void check(bool c,const char*m){++checks;if(!c && ++failures<12)std::cerr<<m<<'\n';}
double value(std::uint64_t b){double x;std::memcpy(&x,&b,sizeof x);return x;}
std::uint64_t ulp(double a,double b){const auto x=bits(a),y=bits(b);return x>y?x-y:y-x;}
struct Environment{
 std::fenv_t saved;
#if defined(__aarch64__)
 std::uint64_t fpcr=0,fpsr=0;
#endif
 Environment(){
#if defined(__aarch64__)
 __asm__ volatile("mrs %0,fpcr":"=r"(fpcr));__asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#endif
 check(std::feholdexcept(&saved)==0,"save/mask env");check(std::fesetround(FE_TONEAREST)==0,"RNE");
 }
 ~Environment(){std::fesetenv(&saved);
#if defined(__aarch64__)
 __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(fpcr):"memory");__asm__ volatile("msr fpsr,%0"::"r"(fpsr):"memory");
#endif
 }
};
int main(){
 std::vector<Pair> data;
 const std::array<double,20> edge{0.,-0.,0x1p-48,std::nextafter(0x1p-48,0.),std::nextafter(0x1p-48,1.),0x1p48,std::nextafter(0x1p48,0.),std::nextafter(0x1p48,INFINITY),1.,-1.,0x1p-511,std::nextafter(0x1p-511,0.),0x1p-600,std::numeric_limits<double>::denorm_min(),std::numeric_limits<double>::max(),INFINITY,-INFINITY,std::numeric_limits<double>::quiet_NaN(),value(0x7ff0000000000001ULL),value(0xfff8000000000023ULL)};
 for(double x:edge)for(double y:edge)data.push_back({x,y});
 for(int exponent:{-48,-47,-1,0,1,47,48})for(int k=0;k<16;++k){
  const double x=std::ldexp(1.+double(k)/16.,exponent);
  for(double ratio:{0.,0x1p-40,.125,.5,.9999999999999999,1.}){data.push_back({x,x*ratio});data.push_back({-x,x*ratio});}
 }
 std::uint64_t rng=7015;
 for(int n=0;n<32768;++n){
  rng=6364136223846793005ull*rng+1;const int exx=int((rng>>32)%97)-48;
  const double x=std::ldexp(1.+double(rng&0xfffff)/1048576.,exx);
  rng=6364136223846793005ull*rng+1;const int eyy=int((rng>>32)%559)-511;
  const double y=std::ldexp(1.+double(rng&0xfffff)/1048576.,eyy);
  data.push_back({n%2?-x:x,n%4?-y:y});
 }
 std::vector<Record> oracle;
 const int originalRound=std::fegetround();
#if defined(__aarch64__)
 std::uint64_t originalFpcr=0,originalFpsr=0;__asm__ volatile("mrs %0,fpcr":"=r"(originalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(originalFpsr));
 constexpr int scopes=2;
#else
 constexpr int scopes=1;
#endif
 {Environment saved;
#if defined(__aarch64__)
 std::uint64_t nearest;__asm__ volatile("mrs %0,fpcr":"=r"(nearest));
#endif
 for(int fz=0;fz<scopes;++fz){
#if defined(__aarch64__)
 const auto selected=(nearest&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);__asm__ volatile("msr fpcr,%0\n\tisb"::"r"(selected):"memory");
 std::uint64_t actual;__asm__ volatile("mrs %0,fpcr":"=r"(actual));check(actual==selected,"FZ exact");
#endif
 check(std::fegetround()==FE_TONEAREST,"RNE remains");
 for(std::size_t i=0;i<data.size();++i){const auto p=data[i];allocationScope=true;const auto got=ex::boundedNormalHypot(p.x,p.y,ex::HypotRnePolicy{});allocationScope=false;const double expected=std::hypot(p.x,p.y);
  if(got.fastUsed){++fastCalls;check(std::isfinite(got.value)&&got.value>0.,"fast finite positive");const auto distance=ulp(got.value,expected);maxUlp=std::max(maxUlp,distance);check(distance<=3,"fast ULP library screen<=3");}
  else{++fallbackCalls;check((std::isnan(got.value)&&std::isnan(expected))||bits(got.value)==bits(expected),"literal fallback value");}
  if((i<1668 && i%5==0)||(i%137==0))oracle.push_back({bits(p.x),bits(p.y),bits(got.value),bits(expected),got.fastUsed,fz});
 }
 // Explicit domain boundaries supplement the broad value/oracle grid.
 check(ex::boundedNormalHypot(0x1p-48,0.,ex::HypotRnePolicy{}).fastUsed,"lower peak inclusive");
 check(!ex::boundedNormalHypot(std::nextafter(0x1p-48,0.),0.,ex::HypotRnePolicy{}).fastUsed,"lower peak exterior fallback");
 check(!ex::boundedNormalHypot(std::nextafter(0x1p48,INFINITY),0.,ex::HypotRnePolicy{}).fastUsed,"upper peak exterior fallback");
 check(!ex::boundedNormalHypot(1.,std::nextafter(0x1p-511,0.),ex::HypotRnePolicy{}).fastUsed,"minor square boundary exterior fallback");
 check(!ex::boundedNormalHypot(-0.,0.,ex::HypotRnePolicy{}).fastUsed,"both zero literal fallback");
 check(ex::boundedNormalHypot(-3.,-4.,ex::HypotRnePolicy{}).fastUsed,"signed components eligible");
 // Witness the corrected lower-component guard and the upper-peak boundary.
 check(!ex::boundedNormalHypot(1.,0x1p-600,ex::HypotRnePolicy{}).fastUsed,"tiny minor fallback");
 check(ex::boundedNormalHypot(1.,0x1p-511,ex::HypotRnePolicy{}).fastUsed,"normal-square minor inclusive");
 check(ex::boundedNormalHypot(0x1p48,0x1p48,ex::HypotRnePolicy{}).fastUsed,"upper inclusive");
 }}
 check(std::fegetround()==originalRound,"restore rounding");
#if defined(__aarch64__)
 std::uint64_t finalFpcr=0,finalFpsr=0;__asm__ volatile("mrs %0,fpcr":"=r"(finalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(finalFpsr));check(finalFpcr==originalFpcr&&finalFpsr==originalFpsr,"restore FPCR/FPSR");
#endif
 const auto processingAllocations=allocations,processingFrees=frees;
 check(allocations==0&&frees==0,"fast and fallback API allocate/free nothing");
 allocationScope=true;auto* witness=::operator new(32);::operator delete(witness);allocationScope=false;
 check(allocations==processingAllocations+1&&frees==processingFrees+1,"allocation hook positive control");
 std::cout<<"{\"processing_allocations\":"<<processingAllocations<<",\"processing_frees\":"<<processingFrees<<",\"passed\":"<<(failures?"false":"true")<<",\"checks\":"<<checks<<",\"failures\":"<<failures<<",\"samples_per_scope\":"<<data.size()<<",\"scopes\":"<<scopes<<",\"fast_calls\":"<<fastCalls<<",\"fallback_calls\":"<<fallbackCalls<<",\"max_ulp_vs_std_hypot\":"<<maxUlp<<",\"oracle_cases\":[";
 for(std::size_t i=0;i<oracle.size();++i){const auto&r=oracle[i];std::cout<<(i?",[":"[")<<r.x<<','<<r.y<<','<<r.result<<','<<r.reference<<','<<(r.fast?"true":"false")<<','<<r.fz<<']';}
 std::cout<<"]}\n";return failures?1:0;
}
