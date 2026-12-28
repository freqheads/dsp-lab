// SPDX-License-Identifier: MIT
// New composition only: exact materialized/query and owned-state witnesses.
#include "runtime_neumaier_negative_repair_access.hpp"
#include <cfenv>
#include <memory>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif

namespace {
using Backend=RollingYinBackend;
using Candidate=NeumaierRollingYin<Backend::neon4SoATwoSum,
    RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>;
using EagerSelected=NeumaierRollingYin<Backend::neon4SoATwoSum>;
using OldSeparate=NeumaierRollingYin<Backend::neon4SoA,
    RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>;
static_assert(static_cast<int>(Backend::scalar)==0&&static_cast<int>(Backend::neon4)==1&&
    static_cast<int>(Backend::neon4TwoSum)==2&&static_cast<int>(Backend::neon4SoA)==3&&
    static_cast<int>(Backend::neon4SoATwoSum)==4,"append-only public ordinals");
static_assert(Candidate::lagStoragePolicy==RollingYinLagStorage::separate);
static_assert(Candidate::lagUpdatePolicy==RollingYinLagUpdate::deferred8);
static_assert(Candidate::startupLagUpdatePolicy==RollingYinStartupLagUpdate::deferred8);
static_assert(Candidate::maximumPendingSamples==7);
static_assert(sizeof(Candidate)==sizeof(OldSeparate)&&alignof(Candidate)==alignof(OldSeparate),
    "new request reuses existing SoA owner layout");
static_assert(std::is_nothrow_move_constructible<Candidate>::value&&
    std::is_nothrow_move_assignable<Candidate>::value&&!std::is_copy_constructible<Candidate>::value);
#if defined(__aarch64__)
static_assert(Candidate::compiledBackend()==Backend::neon4TwoSum,"actual paired arithmetic receipt");
static_assert(OldSeparate::compiledBackend()==Backend::neon4,"old SoA receipt unchanged");
#else
static_assert(Candidate::compiledBackend()==Backend::scalar,"honest scalar Neumaier fallback");
#endif
bool monitoring=false;
std::uint64_t allocations=0,frees=0,checks=0,failures=0,queries=0;
std::uint64_t pendingSeen[8]{};
std::uint64_t bits(double value){std::uint64_t out;std::memcpy(&out,&value,8);return out;}
void check(bool ok,const char* message){++checks;if(!ok&&++failures<=16)std::fprintf(stderr,"FAIL %s\n",message);}
void exact(double a,double b,const char* what,std::size_t frame,std::size_t lag,std::size_t pending){
    ++checks;if(bits(a)!=bits(b)&&++failures<=16)
        std::fprintf(stderr,"DIFFERENCE %s frame=%zu lag=%zu pending=%zu left=%016llx right=%016llx\n",
            what,frame,lag,pending,static_cast<unsigned long long>(bits(a)),static_cast<unsigned long long>(bits(b)));
}
void resultEqual(const RollingYinResult& a,const RollingYinResult& b){
    check(a.ready==b.ready&&a.updated==b.updated&&a.voiced==b.voiced&&
        a.samplesSeen==b.samplesSeen&&a.estimateSample==b.estimateSample,"exact result flags/publication clocks");
    exact(a.frequencyHz,b.frequencyHz,"frequency",a.samplesSeen,0,0);
    exact(a.periodSamples,b.periodSamples,"period",a.samplesSeen,0,0);
    exact(a.confidence,b.confidence,"confidence",a.samplesSeen,0,0);
    exact(a.rms,b.rms,"energy RMS",a.samplesSeen,0,0);
}
// Test-only deep copy outside the monitored processing interval; no runtime API added.
Candidate clone(const Candidate& a){
    Candidate b;b.config_=a.config_;b.result_=a.result_;b.history_=a.history_;
    b.normalized_=a.normalized_;b.differences_=a.differences_;b.nonzeroPairs_=a.nonzeroPairs_;
    b.energy_=a.energy_;b.minimumLag_=a.minimumLag_;b.maximumLag_=a.maximumLag_;
    b.required_=a.required_;b.write_=a.write_;b.count_=a.count_;b.sinceEstimate_=a.sinceEstimate_;
    b.nonzeroEnergy_=a.nonzeroEnergy_;b.maximumInput_=a.maximumInput_;b.prepared_=a.prepared_;
    b.pending_=a.pending_;return b;
}
void ownedEqual(const Candidate& a,const Candidate& b){
    resultEqual(a.result_,b.result_);
    check(a.write_==b.write_&&a.count_==b.count_&&a.pending_==b.pending_&&
        a.sinceEstimate_==b.sinceEstimate_&&a.nonzeroEnergy_==b.nonzeroEnergy_&&
        a.minimumLag_==b.minimumLag_&&a.maximumLag_==b.maximumLag_&&a.required_==b.required_&&
        a.prepared_==b.prepared_,"const query preserves complete scalar owner state");
    exact(a.maximumInput_,b.maximumInput_,"input bound",0,0,0);
    exact(a.energy_.high,b.energy_.high,"energy high",0,0,0);
    exact(a.energy_.low,b.energy_.low,"energy low",0,0,0);
    check(a.history_.size()==b.history_.size()&&a.normalized_.size()==b.normalized_.size(),"owner extents");
    for(std::size_t i=0;i<a.history_.size();++i)exact(a.history_[i],b.history_[i],"history",0,i,a.pending_);
    for(std::size_t i=0;i<a.normalized_.size();++i)exact(a.normalized_[i],b.normalized_[i],"normalized",0,i,a.pending_);
    for(std::size_t i=0;i<a.nonzeroPairs_.size();++i){
        check(a.nonzeroPairs_[i]==b.nonzeroPairs_[i],"nonzero count query transaction");
        exact(a.differences_[i].high,b.differences_[i].high,"owner high",0,i,a.pending_);
        exact(a.differences_[i].low,b.differences_[i].low,"owner low",0,i,a.pending_);
    }
}
struct Environment{
    std::fenv_t saved{};
#if defined(__aarch64__)
    std::uint64_t fpcr=0,fpsr=0,nearest=0;
#elif defined(__SSE__)
    unsigned csr=0,nearest=0;
#endif
    Environment(){
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr":"=r"(fpcr));__asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#elif defined(__SSE__)
        csr=_mm_getcsr();
#endif
        check(std::feholdexcept(&saved)==0&&std::fesetround(FE_TONEAREST)==0,"masked RNE scope");
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr":"=r"(nearest));
#elif defined(__SSE__)
        nearest=_mm_getcsr();
#endif
    }
    void select(int fz){
#if defined(__aarch64__)
        auto value=(nearest&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(value):"memory");
        std::uint64_t actual;__asm__ volatile("mrs %0,fpcr":"=r"(actual));check(actual==value,"actual ARM FZ");
#elif defined(__SSE__)
        auto value=(nearest&~((1u<<15)|(1u<<6)))|(unsigned(fz)<<15);_mm_setcsr(value);
        check(_mm_getcsr()==value,"actual SSE FTZ, DAZ off");
#else
        (void)fz;
#endif
    }
    ~Environment(){std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(fpcr):"memory");__asm__ volatile("msr fpsr,%0"::"r"(fpsr):"memory");
#elif defined(__SSE__)
        _mm_setcsr(csr);
#endif
    }
};
void exercise(std::size_t window,int scenario){
    RollingYinConfig config;config.sampleRate=8000;config.minHz=500;config.maxHz=2000;
    config.windowSamples=window;config.estimateCadence=29;config.silenceRms=1.e-7;
    Candidate tracker;EagerSelected eager;tracker.prepare(config);eager.prepare(config);
    const auto required=tracker.requiredHistorySamples();
    check(required==eager.requiredHistorySamples(),"unchanged first-ready geometry");
    std::vector<double> current(tracker.maximumLag()+2);
    std::uint32_t random=913;
    std::uint64_t firstReady=0;
    for(std::size_t frame=0;frame<required+256;++frame){
        random=1664525u*random+1013904223u;
        double x=double(int(random>>16)-32768)*0x1p-19;
        if(scenario==1)x=.125*std::sin(.173*double(frame));
        if(scenario==2)x=frame%3?0x1p-520:-0x1p-530;
        if(scenario==3)x=frame%5==0?.5:frame%5==1?-0x1p-40:0.;
        if(scenario==4&&frame==required+5)x=std::numeric_limits<double>::quiet_NaN();
        if(scenario==4&&frame==required+11)x=std::numeric_limits<double>::infinity();
        if(frame>required+128)x=0.;
        monitoring=true;const auto a=tracker.push(x),b=eager.push(x);monitoring=false;
        if(a.ready&&!firstReady)firstReady=a.samplesSeen;
        resultEqual(a,b);
        check(tracker.pending_<=7,"pending bound before any forced materialization");
        ++pendingSeen[tracker.pending_];
        auto before=clone(tracker),materialized=clone(tracker);
        monitoring=true;
        for(std::size_t lag=0;lag<=tracker.maximumLag()+1;++lag){current[lag]=tracker.differenceAtLag(lag);++queries;}
        ownedEqual(tracker,before);
        materialized.flushPendingLagSums();
        check(materialized.pending_==0,"partial batch materializes selected policy");
        resultEqual(materialized.result(),tracker.result());
        for(std::size_t lag=0;lag<=tracker.maximumLag()+1;++lag){
            exact(current[lag],materialized.differenceAtLag(lag),"current query vs selected flush",frame,lag,tracker.pending_);
            exact(materialized.differences_[lag].high,eager.differences_[lag].high,"materialized high vs eager selected",frame,lag,tracker.pending_);
            exact(materialized.differences_[lag].low,eager.differences_[lag].low,"materialized low vs eager selected",frame,lag,tracker.pending_);
            check(materialized.nonzeroPairs_[lag]==eager.nonzeroPairs_[lag],"exact current pair counts at frontiers/seams");
            if(a.updated)exact(tracker.normalizedDifferenceAtLag(lag),eager.normalizedDifferenceAtLag(lag),"publication curve",frame,lag,tracker.pending_);
        }
        exact(tracker.energy_.high,eager.energy_.high,"scalar energy high",frame,0,tracker.pending_);
        exact(tracker.energy_.low,eager.energy_.low,"scalar energy low",frame,0,tracker.pending_);
        monitoring=false;
        if(frame==required+3){
            Candidate moved(std::move(tracker));check(!tracker.prepared(),"move source unprepared");
            tracker=std::move(moved);check(!moved.prepared(),"move assignment source unprepared");
        }
    }
    check(firstReady==required,"first readiness sample unchanged");
    monitoring=true;tracker.flushPendingLagSums();monitoring=false;
    for(std::size_t lag=1;lag<=tracker.maximumLag()+1;++lag){
        check(tracker.nonzeroPairs_[lag]==0,"complete chronological quiet tail clears counts");
        exact(tracker.differences_[lag].high,0.,"quiet high clear",0,lag,0);
        exact(tracker.differences_[lag].low,0.,"quiet low clear",0,lag,0);
    }
    const auto before=clone(tracker);auto invalid=config;invalid.sampleRate=0.;bool rejected=false;
    try{tracker.prepare(invalid);}catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"invalid prepare rejected");ownedEqual(tracker,before);
    monitoring=true;tracker.reset();monitoring=false;
    check(tracker.pending_==0&&tracker.result().samplesSeen==0&&!tracker.ready(),"reset clears pending/history/publication");
}
} // namespace
void* operator new(std::size_t n){if(monitoring)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{if(monitoring&&p)++frees;std::free(p);}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,std::size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::size_t)noexcept{::operator delete(p);}
int main(){
    require(Candidate::requestedBackend==Backend::neon4SoATwoSum,"explicit new request");
    const auto rounding=std::fegetround();
#if defined(__aarch64__)
    std::uint64_t callerFpcr,callerFpsr;
    __asm__ volatile("mrs %0,fpcr":"=r"(callerFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(callerFpsr));
#elif defined(__SSE__)
    const auto callerCsr=_mm_getcsr();
#endif
#if defined(__aarch64__)||defined(__SSE__)
    constexpr int scopes=2;
#else
    constexpr int scopes=1;
#endif
    {Environment env;for(int fz=0;fz<scopes;++fz){env.select(fz);
        for(std::size_t window:{std::size_t(2),std::size_t(3),std::size_t(7),std::size_t(8),std::size_t(31)})
            for(int scenario=0;scenario<5;++scenario)exercise(window,scenario);
    }}
    check(std::fegetround()==rounding,"caller rounding restored");
#if defined(__aarch64__)
    std::uint64_t finalFpcr,finalFpsr;
    __asm__ volatile("mrs %0,fpcr":"=r"(finalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(finalFpsr));
    check(finalFpcr==callerFpcr&&finalFpsr==callerFpsr,"caller FPCR/FPSR restored exactly");
#elif defined(__SSE__)
    check(_mm_getcsr()==callerCsr,"caller MXCSR restored exactly");
#endif
    for(const auto count:pendingSeen)check(count>0,"every pending length0..7 observed");
    check(allocations==0&&frees==0,"push/query/flush/reset processing allocation and free counts");
    const auto processingAllocations=allocations,processingFrees=frees;
    monitoring=true;void* witness=::operator new(32);::operator delete(witness);monitoring=false;
    check(allocations==1&&frees==1,"allocation positive control");
    std::printf("{\"checks\":%llu,\"failures\":%llu,\"queries\":%llu,\"scopes\":%d,\"requested\":4,\"compiled\":%d,\"storage\":1,\"candidate_bytes\":%zu,\"candidate_alignment\":%zu,\"old_soa_bytes\":%zu,\"old_soa_alignment\":%zu,\"processing_allocations\":%llu,\"processing_frees\":%llu}\n",
        static_cast<unsigned long long>(checks),static_cast<unsigned long long>(failures),
        static_cast<unsigned long long>(queries),scopes,int(Candidate::compiledBackend()),
        sizeof(Candidate),alignof(Candidate),sizeof(OldSeparate),alignof(OldSeparate),
        static_cast<unsigned long long>(processingAllocations),static_cast<unsigned long long>(processingFrees));
    return failures?1:0;
}
