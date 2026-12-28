// Frozen member-level same-platform preservation probe; no audio output.
#define BlockedRollingYin8 FrozenBlockedRollingYin8
#ifndef DSP_LAB_FROZEN_BLOCKED_YIN_HEADER
#error "Supply DSP_LAB_FROZEN_BLOCKED_YIN_HEADER as a quoted frozen runtime_blocked_yin.hpp path"
#endif
#include DSP_LAB_FROZEN_BLOCKED_YIN_HEADER
#undef BlockedRollingYin8
#include <dsp_lab/runtime_blocked_yin.hpp>
#include <cfenv>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <limits>
namespace rt=dsp_lab::runtime;
using Current=rt::experimental::BlockedRollingYin8;
using Frozen=rt::experimental::FrozenBlockedRollingYin8;
std::uint64_t checks=0,failures=0;
unsigned onsetPhases=0,quietPhases=0,lateQuietPhases=0,reentryPhases=0;
bool number(double a,double b){++checks;return(std::isnan(a)&&std::isnan(b))||std::memcmp(&a,&b,sizeof a)==0;}
void check(bool value,const char* what,std::size_t n){if(!value){if(failures++<8)std::fprintf(stderr,"%s at sample %zu\n",what,n);}}
void run(double rate,std::size_t window,unsigned phase){
 rt::RollingYinConfig c;c.sampleRate=rate;c.minHz=65.;c.maxHz=1000.;c.windowSamples=window;c.estimateCadence=29;
 Current a;Frozen b;a.prepare(c);b.prepare(c);
 const auto span=a.requiredHistorySamples()+16;
 const auto samples=span*7+phase;
 for(std::size_t i=0;i<samples;++i){
  const auto part=i<phase?7:(i-phase)/span;double x=0.;
  if(part==0||part==4||part==6)x=.1*std::sin(6.283185307179586*220.*double(i)/rate)+.03*std::cos(6.283185307179586*441.*double(i)/rate);
  if(part==2)x=(i%2?1.:-1.)*1.e-162;
  if(part==3&&i%7==0)x=-0.;
  if(i==3*span+7){a.reset();b.reset();}
  if(i==phase)onsetPhases|=1u<<a.blockPhase();
  if(i==phase+span)quietPhases|=1u<<a.blockPhase();
  if(i==phase+5*span)lateQuietPhases|=1u<<a.blockPhase();
  if(i==phase+6*span)reentryPhases|=1u<<a.blockPhase();
  const auto aa=a.push(x),bb=b.push(x);
  check(aa.updated==bb.updated&&aa.ready==bb.ready&&aa.voiced==bb.voiced&&aa.samplesSeen==bb.samplesSeen&&aa.estimateSample==bb.estimateSample,"clock or validity",i);
  check(number(aa.frequencyHz,bb.frequencyHz)&&number(aa.periodSamples,bb.periodSamples)&&number(aa.confidence,bb.confidence)&&number(aa.rms,bb.rms),"result value",i);
  if(i%31==0||aa.updated||part==1||part==5){
   for(std::size_t lag=0;lag<=a.maximumLag()+2;++lag){
    check(number(a.differenceAtLag(lag),b.differenceAtLag(lag)),"difference curve",i);
    check(number(a.normalizedDifferenceAtLag(lag),b.normalizedDifferenceAtLag(lag)),"normalized curve",i);
   }
  }
 }
}
int main(){
 std::fenv_t saved;std::feholdexcept(&saved);std::fesetround(FE_TONEAREST);
#if defined(__aarch64__)
 std::uint64_t old=0;__asm__ volatile("mrs %0,fpcr":"=r"(old));
 for(unsigned fz=0;fz<2;++fz){const auto mode=(old&~((std::uint64_t(3)<<22)|(std::uint64_t(1)<<24)))|(std::uint64_t(fz)<<24);__asm__ volatile("msr fpcr,%0\n\tisb"::"r"(mode):"memory");
#else
 for(unsigned fz=0;fz<1;++fz){(void)fz;
#endif
  for(double rate:{8000.,44100.,48000.,96000.,192000.})for(unsigned p=0;p<8;++p){
   auto w=std::size_t(std::ceil(rate/65./32.))*32;run(rate,w,p);
  }
 }
#if defined(__aarch64__)
 __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(old):"memory");
#endif
 std::fesetenv(&saved);
 check(onsetPhases==255&&quietPhases==255&&lateQuietPhases==255&&reentryPhases==255,"all8 onset/quiet/reentry phases",0);
 std::printf("{\"schema\":\"blocked-zero36-frozen-equivalence-v2\",\"checks\":%llu,\"failures\":%llu,\"onset_phase_mask\":%u,\"quiet_phase_mask\":%u,\"late_quiet_phase_mask\":%u,\"reentry_phase_mask\":%u}\n",(unsigned long long)checks,(unsigned long long)failures,onsetPhases,quietPhases,lateQuietPhases,reentryPhases);
 return failures?1:0;
}
