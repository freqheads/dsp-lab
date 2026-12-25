// SPDX-License-Identifier: MIT
// Exact public contracts for explicitly deferred acquisition updates.
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <utility>
#include <type_traits>

namespace { bool monitoring=false; std::uint64_t allocations=0,frees=0,checks=0,failures=0,pushes=0; }
void* operator new(std::size_t n){if(monitoring)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{if(monitoring&&p)++frees;std::free(p);}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,std::size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::size_t)noexcept{::operator delete(p);}
namespace {
using namespace dsp_lab::runtime;
void check(bool ok,const char* message){++checks;if(!ok&&++failures<=12)std::cerr<<"FAIL: "<<message<<'\n';}
bool equal(double a,double b){return std::memcmp(&a,&b,sizeof a)==0;}
void compareResult(const RollingYinResult& a,const RollingYinResult& b){
 check(a.ready==b.ready&&a.updated==b.updated&&a.voiced==b.voiced&&a.samplesSeen==b.samplesSeen&&a.estimateSample==b.estimateSample,"identical complete public estimate clock/flags");
 for(auto pair: {std::array<double,2>{a.frequencyHz,b.frequencyHz},{a.periodSamples,b.periodSamples},{a.confidence,b.confidence},{a.rms,b.rms}})check(equal(pair[0],pair[1]),"bit-identical complete public estimate values");
}
struct Cell{double rate,minHz,maxHz;std::size_t window,cadence,tail;};
constexpr std::array<Cell,8> Cells{{
 {44100,65,1000,704,29,2200},{8000,65,1000,2,1,400},{8000,65,1000,4,9,400},
 {8000,65,1000,7,3,400},{8000,65,1000,8,8,400},{8000,2000,3900,2,1,400},
 {8000,2000,3900,3,2,400},{48000,65,1000,768,32,1200}
}};
template<RollingYinBackend Backend> void run(const Cell& cell,int scenario){
 using Baseline=NeumaierRollingYin<Backend,RollingYinLagUpdate::deferred8>;
 using ExplicitEager=NeumaierRollingYin<Backend,RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::eager>;
 using Candidate=NeumaierRollingYin<Backend,RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>;
 static_assert(std::is_same<Baseline,ExplicitEager>::value,"two-argument source API is explicit eager startup");
 static_assert(sizeof(Baseline)==sizeof(Candidate),"startup policy adds no object storage");
 static_assert(Baseline::startupLagUpdatePolicy==RollingYinStartupLagUpdate::eager,"old source API retains eager startup");
 RollingYinConfig cfg;cfg.sampleRate=cell.rate;cfg.minHz=cell.minHz;cfg.maxHz=cell.maxHz;
 cfg.windowSamples=cell.window;cfg.estimateCadence=cell.cadence;cfg.silenceRms=1.e-6;
 auto baseline=std::make_unique<Baseline>();auto candidate=std::make_unique<Candidate>();
 baseline->prepare(cfg);candidate->prepare(cfg);
 const auto required=baseline->requiredHistorySamples(),count=required+cell.tail;
 check(required==candidate->requiredHistorySamples(),"unchanged actual required history");
 std::uint32_t rng=113;
 std::uint64_t firstReady=0,firstEstimate=0;
 for(std::size_t n=0;n<count;++n){
  rng=1664525u*rng+1013904223u;
  double x=(double(int((rng>>8)&65535))-32768.)*0x1p-19;
  if(scenario==0)x=.125*std::sin(6.2831853071795864769*220.*double(n)/cell.rate);
  if(scenario==1&&n>required+cell.tail/3)x=0.;
  if(scenario==2){
   if(n==5||n==required+31)x=std::numeric_limits<double>::quiet_NaN();
   if(n==11)x=std::numeric_limits<double>::infinity();
  }
  if(scenario==4)x=n%3==0?0.:n%3==1?0x1p-520:-0x1p-530;
  if(scenario==3&&n==3){baseline=std::make_unique<Baseline>(std::move(*baseline));candidate=std::make_unique<Candidate>(std::move(*candidate));}
  monitoring=true;
  const auto a=baseline->push(x),b=candidate->push(x);++pushes;
  if(a.ready&&firstReady==0)firstReady=a.samplesSeen;
  if(a.updated&&firstEstimate==0)firstEstimate=a.estimateSample;
  check(a.ready==b.ready&&a.updated==b.updated&&a.voiced==b.voiced&&a.samplesSeen==b.samplesSeen&&a.estimateSample==b.estimateSample,"push clock/state matches before any explicit flush");
  if(scenario==3&&(n%11==3)){baseline->flushPendingLagSums();candidate->flushPendingLagSums();}
  check(baseline->result().samplesSeen==a.samplesSeen&&candidate->result().samplesSeen==b.samplesSeen,"explicit startup flush never advances source clock");
  for(auto lag: {std::size_t(1),baseline->minimumLag(),baseline->maximumLag(),baseline->maximumLag()+1}){
   const auto av=baseline->differenceAtLag(lag),bv=candidate->differenceAtLag(lag);
   check(equal(av,bv),"bit-identical current difference and unavailable-NaN query");
  }
  if(a.updated){
   for(std::size_t lag=0;lag<=baseline->maximumLag()+1;++lag)
    check(equal(baseline->normalizedDifferenceAtLag(lag),candidate->normalizedDifferenceAtLag(lag)),"bit-identical entire normalized curve at every publication");
   for(std::size_t lag=1;lag<=baseline->maximumLag()+1;++lag)
    check(equal(baseline->differenceAtLag(lag),candidate->differenceAtLag(lag)),"bit-identical entire current difference curve at every publication");
  }
  monitoring=false;
  compareResult(a,b);
 }
 if(scenario!=2)check(firstReady==required&&firstEstimate==required,"first readiness and estimate remain at exact required sample");
 monitoring=true;baseline->reset();candidate->reset();monitoring=false;
 check(baseline->result().samplesSeen==0&&candidate->result().samplesSeen==0,"reset discards complete history");
 for(std::size_t n=0;n<required+8;++n){
  const double x=n%3?.03125:0.;monitoring=true;
  const auto a=baseline->push(x),b=candidate->push(x);++pushes;monitoring=false;
  compareResult(a,b);
 }
}
}
// These tests temporarily establish a masked-trap nearest environment and
// restore both the standard environment and the raw ARM registers afterward.
class FloatingEnvironment {
 std::fenv_t saved_{};
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
 std::uint64_t fpcr_=0,fpsr_=0;
#endif
 bool saved=false;
public:
 FloatingEnvironment(){
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
  __asm__ __volatile__("mrs %0, fpcr":"=r"(fpcr_));
  __asm__ __volatile__("mrs %0, fpsr":"=r"(fpsr_));
#endif
  saved=std::feholdexcept(&saved_)==0;
  check(saved,"save and mask floating environment");
  check(std::fesetround(FE_TONEAREST)==0,"nearest rounding supported");
 }
 ~FloatingEnvironment(){
  if(saved)(void)std::fesetenv(&saved_);
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
  __asm__ __volatile__("msr fpcr, %0\n\tisb"::"r"(fpcr_):"memory");
  __asm__ __volatile__("msr fpsr, %0"::"r"(fpsr_):"memory");
#endif
 }
};
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
class ScopedArmFz {
 std::uint64_t saved_=0;
public:
 explicit ScopedArmFz(int flush){
  __asm__ __volatile__("mrs %0, fpcr":"=r"(saved_));
  const auto selected=(saved_&~(std::uint64_t(1)<<24))|(std::uint64_t(flush)<<24);
  __asm__ __volatile__("msr fpcr, %0\n\tisb"::"r"(selected):"memory");
  std::uint64_t observed=0;__asm__ __volatile__("mrs %0, fpcr":"=r"(observed));
  check(observed==selected,"native ARM FZ scope applied exactly");
  check(std::fegetround()==FE_TONEAREST,"FZ scope retains nearest rounding");
 }
 ~ScopedArmFz(){__asm__ __volatile__("msr fpcr, %0\n\tisb"::"r"(saved_):"memory");}
};
#endif
int main(){
 static_assert(static_cast<int>(dsp_lab::runtime::RollingYinStartupLagUpdate::eager)==0);
 static_assert(static_cast<int>(dsp_lab::runtime::RollingYinStartupLagUpdate::deferred8)==1);
 const int originalRounding=std::fegetround();
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
 std::uint64_t originalFpcr=0,originalFpsr=0;
 __asm__ __volatile__("mrs %0, fpcr":"=r"(originalFpcr));
 __asm__ __volatile__("mrs %0, fpsr":"=r"(originalFpsr));
 constexpr int scopes=2;
#else
 constexpr int scopes=1;
#endif
 {
  FloatingEnvironment environment;
  for(int fz=0;fz<scopes;++fz){
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
   ScopedArmFz flush(fz);
#else
   (void)fz;
#endif
   for(const auto& cell:Cells)for(int scenario=0;scenario<5;++scenario){
    run<dsp_lab::runtime::RollingYinBackend::scalar>(cell,scenario);
    run<dsp_lab::runtime::RollingYinBackend::neon4>(cell,scenario);
    run<dsp_lab::runtime::RollingYinBackend::neon4SoA>(cell,scenario);
   }
  }
 }
 check(std::fegetround()==originalRounding,"restore caller rounding mode");
#if defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
 std::uint64_t finalFpcr=0,finalFpsr=0;
 __asm__ __volatile__("mrs %0, fpcr":"=r"(finalFpcr));
 __asm__ __volatile__("mrs %0, fpsr":"=r"(finalFpsr));
 check(finalFpcr==originalFpcr&&finalFpsr==originalFpsr,"restore complete caller ARM FPCR and FPSR");
#endif
 const auto processingAllocations=allocations,processingFrees=frees;
 check(processingAllocations==0&&processingFrees==0,"push/reset/flush/query allocate and free nothing");
 monitoring=true;auto* witness=::operator new(32);::operator delete(witness);monitoring=false;
 check(allocations==processingAllocations+1&&frees==processingFrees+1,"allocation interception positive control");
 std::cout<<"{\"passed\":"<<(failures?"false":"true")<<",\"checks\":"<<checks<<",\"failures\":"<<failures
  <<",\"pushes\":"<<pushes<<",\"cells\":8,\"scenarios\":5,\"backends\":3,\"environment_scopes\":"<<scopes
  <<",\"native_arm64_fz_scopes\":"<<(scopes==2?2:0)<<",\"processing_allocations\":"<<processingAllocations
  <<",\"processing_frees\":"<<processingFrees<<"}\n";
 return failures?1:0;
}
