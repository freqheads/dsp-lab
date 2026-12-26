// SPDX-License-Identifier: MIT
// Bounded independent newest-W oracles; changed grouping is not old-bit parity.
#include <dsp_lab/runtime_blocked_yin.hpp>
#include "runtime_fft_yin_reference.hpp"
#include "allocation_test_attributes.hpp"
#include <algorithm>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>
#if defined(_MSC_VER)
#include <malloc.h>
#endif

#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__)
#error blocked_yin_contract_test_requires_ordinary_finite_arithmetic
#endif

namespace {
namespace rt = dsp_lab::runtime;
using Tracker = rt::experimental::BlockedRollingYin8;
using Config = rt::RollingYinConfig;
using Result = rt::RollingYinResult;
static_assert(Tracker::blockSize == 8 && !Tracker::preservesAccumulatorSequence,
              "separate intentionally regrouped API");
static_assert(!std::is_copy_constructible<Tracker>::value && !std::is_copy_assignable<Tracker>::value,
              "one serialized owner");
static_assert(std::is_nothrow_move_constructible<Tracker>::value && std::is_nothrow_move_assignable<Tracker>::value,
              "suspended ownership transfer");
using Push = Result (Tracker::*)(double) noexcept;
using OrdinaryPush = Result (rt::RollingYin::*)(double) noexcept;
static_assert(std::is_same<decltype(&Tracker::push), Push>::value, "public by-value push");
static_assert(std::is_same<decltype(&rt::RollingYin::push), OrdinaryPush>::value,
              "including the additive header preserves ordinary push signature");
static_assert(sizeof(double) == sizeof(std::uint64_t), "binary64 diagnostics");

enum class Phase : unsigned { none, processing, reset, setup };
Phase memoryPhase = Phase::none;
std::array<std::uint64_t, 4> allocations{}, frees{};
std::size_t failCountdown = 0, allocationFailureHits = 0;
volatile void* allocationSink = nullptr;
volatile std::uint64_t valueSink = 0;
std::uint64_t checks = 0, failures = 0, rawChecks = 0, normalizedChecks = 0;
std::uint64_t estimateChecks = 0, firstReadyCases = 0, oracleCases = 0;
std::uint64_t allocationControls = 0, failedPrepareControls = 0, moveControls = 0;
unsigned firstReadyPhases = 0, currentPhases = 0, estimatePhases = 0;
long double largestRawError = 0.L, largestNormalizedError = 0.L, largestRmsError = 0.L;
const char* activeCase = "startup";
std::size_t activeWindow = 0, activeSample = 0, activeLag = 0;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) {
        ++failures;
        if (failures <= 24)
            std::fprintf(stderr, "FAIL case=%s W=%zu sample=%zu lag=%zu: %s\n",
                         activeCase, activeWindow, activeSample, activeLag, message);
    }
}
struct MemoryScope {
    Phase previous;
    explicit MemoryScope(Phase phase) noexcept : previous(memoryPhase) { memoryPhase = phase; }
    ~MemoryScope() { memoryPhase = previous; }
};
std::uint64_t bits(double x) noexcept {
    std::uint64_t value = 0; std::memcpy(&value, &x, sizeof value); return value;
}
bool sameNumber(double a, double b) noexcept {
    return (std::isnan(a) && std::isnan(b)) || bits(a) == bits(b);
}
bool sameResult(const Result& a, const Result& b, bool clocks = true) noexcept {
    return a.ready == b.ready && a.voiced == b.voiced && a.updated == b.updated &&
        sameNumber(a.frequencyHz,b.frequencyHz) && sameNumber(a.periodSamples,b.periodSamples) &&
        sameNumber(a.confidence,b.confidence) && sameNumber(a.rms,b.rms) &&
        (!clocks || (a.samplesSeen == b.samplesSeen && a.estimateSample == b.estimateSample));
}
void near(double actual, long double expected, long double absolute, long double relative,
          long double& largest, const char* message) {
    const long double error = std::abs(static_cast<long double>(actual) - expected);
    if (std::isfinite(error)) largest = std::max(largest,error);
    const bool accepted = std::isfinite(actual) && std::isfinite(expected) &&
        error <= absolute + relative * std::abs(expected);
    if (!accepted && failures < 24)
        std::fprintf(stderr,"DIAGNOSTIC actual=%.17g literal=%.21Lg error=%.21Lg bound=%.21Lg\n",
                     actual,expected,error,absolute+relative*std::abs(expected));
    check(accepted,message);
}

// Same established masked-RNE/native-FZ scope used by FFT-YIN contract tests.
// The tracker never owns this environment and sticky status equality is not claimed.
struct Environment {
    std::fenv_t saved{};
#if defined(__aarch64__)
    std::uint64_t fpcr = 0, fpsr = 0, selected = 0;
#endif
    explicit Environment(int fz) {
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr" : "=r"(fpcr));
        __asm__ volatile("mrs %0,fpsr" : "=r"(fpsr));
#endif
        check(std::feholdexcept(&saved) == 0,"save and mask caller exceptions");
        check(std::fesetround(FE_TONEAREST) == 0,"establish RNE");
#if defined(__aarch64__)
        constexpr std::uint64_t modes = (std::uint64_t(3)<<22) | (std::uint64_t(1)<<24);
        constexpr std::uint64_t traps = (std::uint64_t(0x1f)<<8) | (std::uint64_t(1)<<15);
        selected = (fpcr & ~(modes | traps)) | (std::uint64_t(fz)<<24);
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(selected) : "memory");
        const std::uint64_t zero = 0;
        __asm__ volatile("msr fpsr,%0" :: "r"(zero) : "memory");
        std::uint64_t actual = 0; __asm__ volatile("mrs %0,fpcr" : "=r"(actual));
        check(actual == selected,"requested FZ/masked/RNE control reads back");
#else
        (void)fz;
#endif
    }
    ~Environment() {
        std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb" :: "r"(fpcr) : "memory");
        __asm__ volatile("msr fpsr,%0" :: "r"(fpsr) : "memory");
#endif
    }
    void preserved() const {
        check(std::fegetround() == FE_TONEAREST,"processing retains RNE");
#if defined(__aarch64__)
        std::uint64_t actual = 0; __asm__ volatile("mrs %0,fpcr" : "=r"(actual));
        check(actual == selected,"processing retains caller FP control");
#endif
    }
};

Config configuration(std::size_t window, std::size_t last = 15, std::size_t cadence = 5) {
    Config c; c.sampleRate = 128.; c.minHz = c.sampleRate / (double(last) + .25);
    c.maxHz = 32.; c.windowSamples = window; c.estimateCadence = cadence;
    c.threshold = .15; c.silenceRms = 1.e-8; return c;
}
double periodic(std::size_t n) {
    constexpr std::array<double,8> values{{0.,.25,.5,.25,0.,-.25,-.5,-.25}};
    return values[n % values.size()];
}
double irregular(std::uint32_t& state) {
    state ^= state<<13; state ^= state>>17; state ^= state<<5;
    return double(int(state & 1023U)-512) / 1024.; // Dyadic, fixed seed/order.
}
long double roundedEnergy(const std::vector<double>& history, std::size_t window) {
    long double value = 0.L;
    for (std::size_t j=0;j<window;++j) {
        const double sample = history[history.size()-1-j];
        volatile double rounded = sample * sample;
        value += static_cast<long double>(rounded);
    }
    return value;
}

// Resolve the independently observed public curve, not a private estimate body
// or an older tracker's bits. Literal-curve numerical accuracy is checked below.
Result resolveObservedCurve(const Config& c,const std::vector<double>& curve,double rms) {
    Result expected; expected.rms = rms;
    if (rms <= c.silenceRms) return expected;
    const auto first = std::size_t(std::ceil(c.sampleRate/c.maxHz));
    const auto last = std::size_t(std::floor(c.sampleRate/c.minHz));
    for (std::size_t at=first;at<=last;++at) {
        if (!(static_cast<long double>(curve[at]) < c.threshold)) continue;
        while (at<last && curve[at+1]<curve[at]) ++at;
        const long double a=curve[at-1],b=curve[at],d=curve[at+1];
        const long double curvature=a-2.L*b+d;
        const long double shift=curvature>0.L ? std::clamp(.5L*(a-d)/curvature,-.5L,.5L) : 0.L;
        expected.periodSamples=std::clamp(double(static_cast<long double>(at)+shift),c.sampleRate/c.maxHz,c.sampleRate/c.minHz);
        expected.frequencyHz=c.sampleRate/expected.periodSamples;
        expected.confidence=std::clamp(1.-double(b),0.,1.); expected.voiced=true; break;
    }
    return expected;
}

void alignedGridCases() {
    using Grid=rt::experimental::BlockedYinEstimateGrid;
    for(std::size_t last=8;last<=15;++last)for(std::size_t cadence:{std::size_t(1),std::size_t(5),std::size_t(8),std::size_t(29),std::size_t(32)}) {
        auto c=configuration(32,last,cadence); Tracker tracker;
        tracker.prepareWithEstimateGrid(c,Grid::nextBlockBoundary);
        check(tracker.estimateGrid()==Grid::nextBlockBoundary,"explicit aligned grid selected");
        const auto required=tracker.requiredHistorySamples();
        const auto first=((required+7)/8)*8,step=((cadence+7)/8)*8;
        std::vector<double> history; history.reserve(384);
        activeCase="explicit-aligned-grid";activeWindow=32;
        std::uint64_t lastEstimate=0;
        for(std::size_t n=1;n<=384;++n) {
            activeSample=n;
            const double value=n<112||n>=288?periodic(n-1):(n<192?0.:periodic(n-1)*0x1p-36);
            history.push_back(value);Result r;
            {MemoryScope scope(Phase::processing);r=tracker.push(value);}
            const bool updated=n>=first&&(n-first)%step==0;
            check(r.ready==(n>=required)&&r.updated==updated&&r.samplesSeen==n,"aligned first readiness and rounded cadence");
            if(updated)lastEstimate=n;
            check(r.estimateSample==lastEstimate,"aligned timestamp is actual input sample, never relabeled");
            if(!updated)continue;
            check(tracker.blockPhase()==0,"aligned estimates avoid partial-block reconstruction");
            const auto literal=independent_fixture::directWindow(history,c.windowSamples,last+1,true);
            long double total=0;
            for(std::size_t lag=1;lag<=last+1;++lag) {
                activeLag=lag;total+=literal[lag];
                near(tracker.differenceAtLag(lag),literal[lag],64.L*c.windowSamples*std::numeric_limits<double>::denorm_min(),2.e-10L,largestRawError,"aligned raw independent window");
                near(tracker.normalizedDifferenceAtLag(lag),total>0?literal[lag]*lag/total:1.L,2.e-9L,2.e-10L,largestNormalizedError,"aligned normalized independent window");
            }
        }
        const auto before=tracker.result();bool rejected=false;
        try {tracker.prepareWithEstimateGrid(c,static_cast<Grid>(99));}catch(const std::invalid_argument&){rejected=true;}
        check(rejected&&sameResult(before,tracker.result())&&tracker.estimateGrid()==Grid::nextBlockBoundary,"invalid grid preserves prepared owner");
        tracker.reset();check(tracker.estimateGrid()==Grid::nextBlockBoundary&&!tracker.ready(),"reset retains explicit grid only");
        Tracker moved=std::move(tracker);check(moved.estimateGrid()==Grid::nextBlockBoundary&&!tracker.prepared(),"move retains grid ownership");
    }
    for(std::size_t last=8;last<=15;++last)for(std::size_t cadence:{std::size_t(1),std::size_t(5),std::size_t(8),std::size_t(29),std::size_t(32)}) {
        auto c=configuration(32,last,cadence);Tracker tracker;
        tracker.prepareWithEstimateGrid(c,Grid::nominalCadenceAtBlockBoundary);
        const auto required=tracker.requiredHistorySamples();
        std::vector<double> history;history.reserve(384);std::uint64_t held=0;
        for(std::size_t n=1;n<=384;++n) {
            const double value=n<160?periodic(n-1):0.;history.push_back(value);
            Result result;{MemoryScope scope(Phase::processing);result=tracker.push(value);}
            const auto request=n>=required?required+(n-required)/cadence*cadence:0;
            const bool due=n%8==0&&request&&request>=n-7;
            check(result.updated==due,"nominal requests rounded independently to next block");
            if(due)held=n;
            check(result.estimateSample==held,"coalesced actual publication timestamp");
            if(!due)continue;
            const auto literal=independent_fixture::directWindow(history,32,last+1,true);long double sum=0;
            for(std::size_t lag=1;lag<=last+1;++lag){sum+=literal[lag];near(tracker.normalizedDifferenceAtLag(lag),sum>0?literal[lag]*lag/sum:1.L,2.e-9L,2.e-10L,largestNormalizedError,"nominal-grid independent normalized window");}
        }
    }
}

void oracleCase(const Config& c,const char* name,unsigned pattern,bool requirePeriod) {
    activeCase=name; activeWindow=c.windowSamples; activeSample=activeLag=0; ++oracleCases;
    Tracker tracker; tracker.prepare(c);
    const auto last=std::size_t(std::floor(c.sampleRate/c.minHz));
    const auto required=c.windowSamples+last+1;
    check(tracker.prepared() && tracker.minimumLag()==std::size_t(std::ceil(c.sampleRate/c.maxHz)) &&
          tracker.maximumLag()==last && tracker.requiredHistorySamples()==required,"public prepared geometry");
    std::vector<double> history, current(last+2), normalized(last+2), held(last+2);
    const std::size_t epoch=c.windowSamples+last+16;
    const std::size_t samples=std::max(4*epoch,3*(required+Tracker::blockSize+1)+17);
    history.reserve(samples); Result previous{}; std::uint32_t rng=0x5e31a927U;
    bool sawVoiced=false,sawLiteralPositiveQuiet=false;
    for (std::size_t n=1;n<=samples;++n) {
        activeSample=n; double sample=periodic(n-1);
        if (pattern==1) sample=irregular(rng);
        if (pattern==2) sample=0.;
        if (pattern==3) sample=.125;
        if (pattern==4) sample*=0x1p-36;
        if (pattern==5) {
            const auto part=(n-1)/epoch;
            if(part==1) sample*=0x1p-36;
            else if(part==2) sample=0.;
            else if(part>=3) sample=irregular(rng);
        }
        history.push_back(sample);
        Result result;
        {MemoryScope scope(Phase::processing);result=tracker.push(sample);}
        const bool ready=n>=required,update=ready&&(n==required||(n-required)%c.estimateCadence==0);
        check(result.samplesSeen==n && result.ready==ready && result.updated==update,"first-ready and estimate clocks");
        check(tracker.blockPhase()==n%8,"accepted samples alone advance fixed8 grid");
        currentPhases|=1U<<tracker.blockPhase();
        if(n==required){++firstReadyCases;firstReadyPhases|=1U<<tracker.blockPhase();}
        if(!ready){
            check(!result.voiced && result.estimateSample==0 && std::isnan(tracker.differenceAtLag(1)) &&
                  std::isnan(tracker.normalizedDifferenceAtLag(0)),"startup does not invent history/curve");
            previous=result;continue;
        }
        const Result before=tracker.result();const auto phaseBefore=tracker.blockPhase();
        {
            MemoryScope scope(Phase::processing);
            for(std::size_t lag=1;lag<=last+1;++lag)current[lag]=tracker.differenceAtLag(lag);
            for(std::size_t lag=0;lag<=last+1;++lag)normalized[lag]=tracker.normalizedDifferenceAtLag(lag);
        }
        check(sameResult(before,tracker.result())&&phaseBefore==tracker.blockPhase(),"queries do not publish/flush/advance state");
        check(std::isnan(tracker.differenceAtLag(0))&&std::isnan(tracker.differenceAtLag(last+2))&&
              std::isnan(tracker.normalizedDifferenceAtLag(last+2)),"query support bounds");
        const auto literal=independent_fixture::directWindow(history,c.windowSamples,last+1,true);
        long double cumulative=0.L;
        for(std::size_t lag=1;lag<=last+1;++lag){
            activeLag=lag;++rawChecks;
            // No unit-level floor hides quiet curves. The sole absolute term
            // is a binary64 subnormal-quantum allowance for these bounded W.
            const long double quantum=64.L*c.windowSamples*std::numeric_limits<double>::denorm_min();
            near(current[lag],literal[lag],quantum,2.e-10L,largestRawError,"current newest-W independent literal pairs");
            check(current[lag]>=0.,"valid bounded raw difference stays nonnegative");
            if(literal[lag]==0.L)check(current[lag]==0.,"structurally zero pair window clears exactly");
            if(pattern==4 && literal[lag]>0.L && current[lag]>0.)sawLiteralPositiveQuiet=true;
            cumulative+=literal[lag];
            if(update){
                ++normalizedChecks;
                const long double expected=cumulative>0.L ? literal[lag]*lag/cumulative : 1.L;
                near(normalized[lag],expected,2.e-9L,2.e-10L,largestNormalizedError,"independent complete-prefix normalized curve");
            }
        }
        activeLag=0;
        if(update){
            ++estimateChecks;estimatePhases|=1U<<tracker.blockPhase();
            check(result.estimateSample==n && normalized[0]==1.,"fresh estimate clock and normalized sentinel");
            const long double expectedRms=std::sqrt(roundedEnergy(history,c.windowSamples)/c.windowSamples);
            near(result.rms,expectedRms,0.L,2.e-10L,largestRmsError,"independent uncentered newest-W RMS");
            const auto expected=resolveObservedCurve(c,normalized,result.rms);
            check(result.voiced==expected.voiced,"first threshold trough policy uses its public curve");
            long double ignored=0.L;
            near(result.periodSamples,expected.periodSamples,2.e-9L,2.e-10L,ignored,"period interpolation policy");
            near(result.frequencyHz,expected.frequencyHz,2.e-9L,2.e-10L,ignored,"frequency from refined period");
            near(result.confidence,expected.confidence,2.e-9L,2.e-10L,ignored,"confidence from selected trough");
            if(requirePeriod){check(result.voiced&&std::lround(result.periodSamples)==8,"known period8 is observed, not skipped/wrong octave");sawVoiced|=result.voiced;}
            if(pattern==2||pattern==3)check(!result.voiced&&result.frequencyHz==0.&&result.confidence==0.,"zero/DC curve is unvoiced");
            if(pattern==4)check(!result.voiced&&result.rms<c.silenceRms,"quiet real statistic does not masquerade as voiced");
            held=normalized;
        }else{
            check(result.estimateSample==previous.estimateSample && result.voiced==previous.voiced &&
                  sameNumber(result.rms,previous.rms)&&sameNumber(result.periodSamples,previous.periodSamples)&&
                  sameNumber(result.frequencyHz,previous.frequencyHz)&&sameNumber(result.confidence,previous.confidence),"between estimates holds prior values and query clock");
            for(std::size_t lag=0;lag<=last+1;++lag)check(sameNumber(normalized[lag],held[lag]),"normalized API is last-estimate curve, not current raw query");
        }
        previous=result;
    }
    if(requirePeriod)check(sawVoiced,"known-period evidence actually occurred");
    if(pattern==4)check(sawLiteralPositiveQuiet,"quiet positive differences cannot pass by becoming zero");
}

struct Snapshot {
    Result result{};std::size_t first=0,last=0,required=0,phase=0;bool prepared=false;
    std::vector<double> raw,normalized;
};
Snapshot snapshot(const Tracker& t){
    Snapshot s;s.result=t.result();s.first=t.minimumLag();s.last=t.maximumLag();s.required=t.requiredHistorySamples();
    s.phase=t.blockPhase();s.prepared=t.prepared();s.raw.resize(s.last+2);s.normalized.resize(s.last+2);
    for(std::size_t k=0;k<s.raw.size();++k){s.raw[k]=t.differenceAtLag(k);s.normalized[k]=t.normalizedDifferenceAtLag(k);}return s;
}
bool sameSnapshot(const Snapshot& a,const Snapshot& b){
    if(!sameResult(a.result,b.result)||a.first!=b.first||a.last!=b.last||a.required!=b.required||a.phase!=b.phase||a.prepared!=b.prepared||a.raw.size()!=b.raw.size())return false;
    for(std::size_t k=0;k<a.raw.size();++k)if(!sameNumber(a.raw[k],b.raw[k])||!sameNumber(a.normalized[k],b.normalized[k]))return false;
    return true;
}
void fill(Tracker& t,std::size_t n){for(std::size_t k=0;k<n;++k)t.push(periodic(k));}

void configurationTransactions(){
    activeCase="configuration-transactions";activeWindow=16;activeSample=activeLag=0;
    const auto c=configuration(16);Tracker owner;owner.prepare(c);fill(owner,91);const auto saved=snapshot(owner);
    std::vector<Config> invalid;
    for(double value:{0.,-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){auto x=c;x.sampleRate=value;invalid.push_back(x);}
    for(double value:{0.,-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){auto x=c;x.minHz=value;invalid.push_back(x);}
    for(double value:{c.minHz,c.sampleRate,.0,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){auto x=c;x.maxHz=value;invalid.push_back(x);}
    for(std::size_t value:{std::size_t(0),std::size_t(7),std::size_t(9),std::size_t(15)}){auto x=c;x.windowSamples=value;invalid.push_back(x);}
    for(double value:{0.,1.,-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){auto x=c;x.threshold=value;invalid.push_back(x);}
    for(double value:{-1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){auto x=c;x.silenceRms=value;invalid.push_back(x);}
    {auto x=c;x.estimateCadence=0;invalid.push_back(x);}
    for(const auto& bad:invalid){bool rejected=false;try{owner.prepare(bad);}catch(const std::invalid_argument&){rejected=true;}catch(...){check(false,"invalid config exception type");}
        check(rejected&&sameSnapshot(saved,snapshot(owner)),"invalid prepare preserves complete observed owner");}
    std::array<Config,3> length{{c,c,c}};
    length[0].sampleRate=10.;length[0].minHz=3.01;length[0].maxHz=3.02;
    length[1].minHz=std::numeric_limits<double>::min();
    length[2].windowSamples=(std::numeric_limits<std::size_t>::max()/8)*8;
    for(const auto& bad:length){bool rejected=false;try{owner.prepare(bad);}catch(const std::length_error&){rejected=true;}catch(...){check(false,"geometry exception type");}
        check(rejected&&sameSnapshot(saved,snapshot(owner)),"empty/overflow geometry transaction");}
}

void resetInputQueriesAndMoves(){
    activeCase="reset-input-query-move";activeWindow=16;activeSample=activeLag=0;
    Tracker empty;check(!empty.prepared()&&!empty.ready()&&empty.requiredHistorySamples()==0&&empty.blockPhase()==0,"default unprepared owner");
    check(empty.push(.25).samplesSeen==0&&std::isnan(empty.differenceAtLag(1)),"unprepared push does not consume input");
    const auto c=configuration(16);Tracker owner,control;owner.prepare(c);control.prepare(c);fill(owner,91);fill(control,91);
    auto moved=std::move(owner);check(sameSnapshot(snapshot(moved),snapshot(control)),"move construction transfers complete observed state");
    check(!owner.prepared()&&!owner.ready()&&owner.requiredHistorySamples()==0&&owner.push(.1).samplesSeen==0,"moved source safely unprepared");++moveControls;
    Tracker target;target.prepare(configuration(32));fill(target,71);target=std::move(moved);
    check(!moved.prepared()&&sameSnapshot(snapshot(target),snapshot(control)),"move assignment replaces owned state");++moveControls;
    auto* alias=&target;const auto beforeSelf=snapshot(target);target=std::move(*alias);check(sameSnapshot(beforeSelf,snapshot(target)),"self move preserves owner");
    for(std::size_t n=0;n<80;++n){const double sample=periodic(91+n);check(sameResult(target.push(sample),control.push(sample)),"moved owner continuation");
        const auto saved=snapshot(target);for(unsigned q=0;q<3;++q)(void)target.differenceAtLag(1+q);check(sameSnapshot(saved,snapshot(target)),"extra queries preserve phase/state");}
    {MemoryScope scope(Phase::reset);target.reset();}
    Tracker fresh;fresh.prepare(c);check(sameSnapshot(snapshot(target),snapshot(fresh)),"reset keeps geometry and restores fresh empty state");
    for(std::size_t n=0;n<100;++n)check(sameResult(target.push(periodic(n)),fresh.push(periodic(n))),"reset/fresh exact own-API replay");
    for(double invalid:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),std::numeric_limits<double>::max()}){
        const auto result=target.push(invalid);check(target.prepared()&&!result.ready&&!result.voiced&&!result.updated&&result.samplesSeen==0&&result.estimateSample==0&&target.blockPhase()==0,"invalid/unsafe sample resets and is discarded");
        check(target.push(.125).samplesSeen==1,"first accepted post-reset sample starts at one");}
    target.reset();const auto last=target.maximumLag();
    const double bound=std::sqrt(std::numeric_limits<double>::max()/(16.*double(c.windowSamples)*double(last+1)));
    check(target.push(bound).samplesSeen==1,"documented inclusive finite-energy bound accepted");
    check(target.push(std::nextafter(bound,std::numeric_limits<double>::infinity())).samplesSeen==0,"first representable value outside guard rejected");
    owner.prepare(c);check(owner.prepared()&&owner.result().samplesSeen==0,"moved source can be prepared again");
}

void allocationTransactions(){
    activeCase="allocation-transactions";activeWindow=16;activeSample=activeLag=0;
    const auto c=configuration(16);Tracker measure;
    const auto before=allocations[unsigned(Phase::setup)];
    {MemoryScope scope(Phase::setup);measure.prepare(c);}
    const auto requests=allocations[unsigned(Phase::setup)]-before;
    check(requests>0&&requests<32,"setup allocation observer has a bounded real positive count");
    for(std::size_t at=1;at<=requests;++at){
        Tracker owner,control;owner.prepare(c);control.prepare(c);fill(owner,91);fill(control,91);
        const auto saved=snapshot(owner);const auto hits=allocationFailureHits;bool threw=false;
        failCountdown=at;
        try{owner.prepare(configuration(32));}catch(const std::bad_alloc&){threw=true;}catch(...){failCountdown=0;check(false,"allocation injection exception type");}
        failCountdown=0;
        check(threw&&allocationFailureHits==hits+1&&sameSnapshot(saved,snapshot(owner)),"every setup allocation failure preserves owner");++failedPrepareControls;
        for(std::size_t n=0;n<41;++n)check(sameResult(owner.push(periodic(91+n)),control.push(periodic(91+n))),"failed prepare preserves future continuation");
        owner.prepare(configuration(32));Tracker fresh;fresh.prepare(configuration(32));
        check(sameSnapshot(snapshot(owner),snapshot(fresh)),"successful prepare after failure starts fresh");
    }
}

void processingAllocationControls(){
    activeCase="processing-allocation-controls";activeWindow=32;activeSample=activeLag=0;
    Tracker owner;owner.prepare(configuration(32));
    const auto a=allocations[unsigned(Phase::processing)],d=frees[unsigned(Phase::processing)];
    const auto ra=allocations[unsigned(Phase::reset)],rd=frees[unsigned(Phase::reset)];
    for(std::size_t n=0;n<300;++n){
        MemoryScope scope(Phase::processing);const auto result=owner.push(periodic(n));
        valueSink=bits(result.frequencyHz)^result.samplesSeen^bits(owner.differenceAtLag(1))^bits(owner.normalizedDifferenceAtLag(0));
    }
    {MemoryScope scope(Phase::reset);owner.reset();}
    {MemoryScope scope(Phase::processing);owner.push(std::numeric_limits<double>::quiet_NaN());}
    check(allocations[unsigned(Phase::processing)]==a&&frees[unsigned(Phase::processing)]==d&&allocations[unsigned(Phase::reset)]==ra&&frees[unsigned(Phase::reset)]==rd,"push/query/reset/invalid reset allocate AND free zero");
    for(Phase phase:{Phase::processing,Phase::reset}){
        const auto aa=allocations[unsigned(phase)],dd=frees[unsigned(phase)];
        {MemoryScope scope(phase);allocationSink=::operator new(17);::operator delete(const_cast<void*>(allocationSink));allocationSink=nullptr;}
        check(allocations[unsigned(phase)]==aa+1&&frees[unsigned(phase)]==dd+1,"scalar allocation/free positive control actually observed");++allocationControls;
        // Keep positive controls out of the reported real-time-operation counts.
        --allocations[unsigned(phase)];--frees[unsigned(phase)];
    }
    const auto aa=allocations[unsigned(Phase::processing)],dd=frees[unsigned(Phase::processing)];
    {MemoryScope scope(Phase::processing);allocationSink=::operator new(64,std::align_val_t(64));::operator delete(const_cast<void*>(allocationSink),std::align_val_t(64));allocationSink=nullptr;}
    check(allocations[unsigned(Phase::processing)]==aa+1&&frees[unsigned(Phase::processing)]==dd+1,"aligned allocation/free positive control actually observed");++allocationControls;
    --allocations[unsigned(Phase::processing)];--frees[unsigned(Phase::processing)];
}
}

// Existing noinline allocation-hook pattern, with a setup-failure countdown.
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t bytes){
    if(memoryPhase!=Phase::none)++allocations[unsigned(memoryPhase)];
    if(failCountdown&&!--failCountdown){++allocationFailureHits;throw std::bad_alloc();}
    if(auto* p=std::malloc(bytes?bytes:1)) {
        return p;
    }
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t bytes){return ::operator new(bytes);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p) noexcept {if(p&&memoryPhase!=Phase::none)++frees[unsigned(memoryPhase)];std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p) noexcept {::operator delete(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,std::size_t) noexcept {::operator delete(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,std::size_t) noexcept {::operator delete(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t bytes,std::align_val_t a){
    if(memoryPhase!=Phase::none)++allocations[unsigned(memoryPhase)];
    if(failCountdown&&!--failCountdown){++allocationFailureHits;throw std::bad_alloc();}
    const auto align=std::size_t(a),count=bytes?bytes:1;
    if(count>std::numeric_limits<std::size_t>::max()-(align-1))throw std::bad_alloc();
#if defined(_MSC_VER)
    if(auto* p=_aligned_malloc(count,align))return p;
#else
    if(auto* p=std::aligned_alloc(align,(count+align-1)/align*align))return p;
#endif
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t bytes,std::align_val_t a){return ::operator new(bytes,a);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,std::align_val_t) noexcept {
    if(p&&memoryPhase!=Phase::none)++frees[unsigned(memoryPhase)];
#if defined(_MSC_VER)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,std::align_val_t a) noexcept {::operator delete(p,a);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,std::size_t,std::align_val_t a) noexcept {::operator delete(p,a);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,std::size_t,std::align_val_t a) noexcept {::operator delete(p,a);}

int main(){
    const int originalRound=std::fegetround(),originalStatus=std::fetestexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
    std::uint64_t originalFpcr=0,originalFpsr=0;
    __asm__ volatile("mrs %0,fpcr":"=r"(originalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(originalFpsr));
    constexpr unsigned scopes=2;
#else
    constexpr unsigned scopes=1;
#endif
    for(unsigned fz=0;fz<scopes;++fz){
        {
            Environment environment{int(fz)};
            firstReadyPhases = currentPhases = estimatePhases = 0;
            for(std::size_t w:{std::size_t(8),std::size_t(16),std::size_t(32)})
                for(std::size_t last=8;last<=15;++last)oracleCase(configuration(w,last,5),"all-first-ready-phases",0,true);
            for(unsigned pattern=1;pattern<=5;++pattern)oracleCase(configuration(32,15,13),"zero-quiet-DC-noise-transition",pattern,false);
            auto normal=configuration(256,32,13);normal.sampleRate=1024.;normal.minHz=1024./32.25;normal.maxHz=256.;
            oracleCase(normal,"normal-window-wrap",5,false);
            configurationTransactions();resetInputQueriesAndMoves();allocationTransactions();processingAllocationControls();
            check(firstReadyPhases==255&&currentPhases==255&&estimatePhases==255,"all8 first-ready/current/query phases exercised");
            alignedGridCases();
            environment.preserved();
        }
        check(std::fegetround()==originalRound&&std::fetestexcept(FE_ALL_EXCEPT)==originalStatus,"restore original standard FP environment");
#if defined(__aarch64__)
        std::uint64_t actualControl=0,actualStatus=0;
        __asm__ volatile("mrs %0,fpcr":"=r"(actualControl));__asm__ volatile("mrs %0,fpsr":"=r"(actualStatus));
        check(actualControl==originalFpcr&&actualStatus==originalFpsr,"restore original FPCR/FPSR");
#endif
    }
    check(allocations[unsigned(Phase::processing)]==0&&frees[unsigned(Phase::processing)]==0&&allocations[unsigned(Phase::reset)]==0&&frees[unsigned(Phase::reset)]==0,"all monitored processing/reset operations stay allocation AND free zero");
    std::printf("{\"schema\":\"dsp-lab-blocked-yin-contracts-v1\",\"checks\":%llu,\"failures\":%llu,\"fp_scopes\":%u,\"block_size\":%zu,\"preserves_accumulator_sequence\":false,\"compiled_lanes\":%u,\"oracle_cases\":%llu,\"raw_checks\":%llu,\"normalized_checks\":%llu,\"estimate_checks\":%llu,\"first_ready_cases\":%llu,\"first_ready_phase_mask\":%u,\"current_phase_mask\":%u,\"estimate_phase_mask\":%u,\"allocation_hook_controls\":%llu,\"failed_prepare_injections\":%llu,\"move_controls\":%llu,\"processing_allocations\":%llu,\"processing_frees\":%llu,\"reset_allocations\":%llu,\"reset_frees\":%llu,\"largest_raw_absolute_error\":%.21Lg,\"largest_normalized_absolute_error\":%.21Lg,\"largest_rms_absolute_error\":%.21Lg,\"scope\":\"bounded independent-literal diagnostics; not old-bit, consumer, CPU or universal error qualification\"}\n",
        (unsigned long long)checks,(unsigned long long)failures,scopes,Tracker::blockSize,Tracker::compiledLaneCount(),
        (unsigned long long)oracleCases,(unsigned long long)rawChecks,(unsigned long long)normalizedChecks,(unsigned long long)estimateChecks,(unsigned long long)firstReadyCases,firstReadyPhases,currentPhases,estimatePhases,
        (unsigned long long)allocationControls,(unsigned long long)failedPrepareControls,(unsigned long long)moveControls,
        (unsigned long long)allocations[unsigned(Phase::processing)],(unsigned long long)frees[unsigned(Phase::processing)],(unsigned long long)allocations[unsigned(Phase::reset)],(unsigned long long)frees[unsigned(Phase::reset)],
        largestRawError,largestNormalizedError,largestRmsError);
    return failures?1:0;
}
