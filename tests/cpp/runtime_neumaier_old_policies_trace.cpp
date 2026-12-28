// SPDX-License-Identifier: MIT
// Complete old-policy observations; compiled against projected-old/current headers.
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <typeinfo>
#include <utility>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
using namespace dsp_lab::runtime;
void word(std::uint64_t value){
#if defined(DSP_LAB_TEST_CORRUPT_OLD_TRACE)
    static bool first=true;if(first){value^=1;first=false;}
#endif
    std::fwrite(&value,sizeof(value),1,stdout);
}
void number(double value){std::uint64_t bits;std::memcpy(&bits,&value,8);word(bits);}
template<class T>void trace(){
    word(sizeof(T));word(alignof(T));word(int(T::requestedBackend));word(int(T::compiledBackend()));
    word(int(T::lagStoragePolicy));word(int(T::lagUpdatePolicy));word(int(T::startupLagUpdatePolicy));
    const auto* name=typeid(T).name();word(std::strlen(name));std::fwrite(name,std::strlen(name),1,stdout);
    T tracker;RollingYinConfig c;c.sampleRate=8000;c.minHz=500;c.maxHz=2000;c.windowSamples=7;c.estimateCadence=13;
    tracker.prepare(c);word(tracker.requiredHistorySamples());
    for(std::size_t i=0;i<384;++i){
        const double x=i<160?(double(int((i*137)%1021))-510.)*0x1p-14:0.;
        const auto r=tracker.push(x);word(r.ready);word(r.voiced);word(r.updated);
        word(r.samplesSeen);word(r.estimateSample);number(r.frequencyHz);number(r.periodSamples);number(r.confidence);number(r.rms);
        for(std::size_t lag=0;lag<=tracker.maximumLag()+1;++lag){number(tracker.differenceAtLag(lag));number(tracker.normalizedDifferenceAtLag(lag));}
        if(i==91){T moved(std::move(tracker));word(tracker.prepared());tracker=std::move(moved);word(moved.prepared());}
    }
    tracker.reset();word(tracker.ready());word(tracker.result().samplesSeen);
}
void all(){
    trace<NeumaierRollingYin<>>();trace<NeumaierRollingYin<RollingYinBackend::neon4>>();
    trace<NeumaierRollingYin<RollingYinBackend::neon4TwoSum>>();trace<NeumaierRollingYin<RollingYinBackend::neon4SoA>>();
    trace<NeumaierRollingYin<RollingYinBackend::scalar,RollingYinLagUpdate::deferred8>>();
    trace<NeumaierRollingYin<RollingYinBackend::neon4,RollingYinLagUpdate::deferred8>>();
    trace<NeumaierRollingYin<RollingYinBackend::neon4SoA,RollingYinLagUpdate::deferred8>>();
    trace<NeumaierRollingYin<RollingYinBackend::scalar,RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>>();
    trace<NeumaierRollingYin<RollingYinBackend::neon4,RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>>();
    trace<NeumaierRollingYin<RollingYinBackend::neon4SoA,RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>>();
}
int main(){
    std::fenv_t saved;if(std::feholdexcept(&saved)!=0||std::fesetround(FE_TONEAREST)!=0)return 2;
#if defined(__aarch64__)
    std::uint64_t fpcr,fpsr;__asm__ volatile("mrs %0,fpcr":"=r"(fpcr));__asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
    for(int fz=0;fz<2;++fz){const auto value=(fpcr&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(value):"memory");word(fz);all();}
    __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(fpcr):"memory");__asm__ volatile("msr fpsr,%0"::"r"(fpsr):"memory");
#elif defined(__SSE__)
    const auto csr=_mm_getcsr();for(int fz=0;fz<2;++fz){_mm_setcsr((csr&~((1u<<15)|(1u<<6)))|(unsigned(fz)<<15));word(fz);all();}_mm_setcsr(csr);
#else
    all();
#endif
    std::fesetenv(&saved);return std::ferror(stdout)?1:0;
}
