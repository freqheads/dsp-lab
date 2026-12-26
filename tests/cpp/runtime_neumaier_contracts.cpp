// SPDX-License-Identifier: MIT
// Independent fixed-window mathematical oracle and streaming API contracts.
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <limits>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
#ifndef TEST_DEFERRED
#define TEST_DEFERRED 0
#endif
#ifndef TEST_TWOSUM
#define TEST_TWOSUM 0
#endif
#ifndef TEST_SOA
#define TEST_SOA 0
#endif
static_assert(!(TEST_TWOSUM && TEST_SOA), "Select one independent backend");
using RollingYin=dsp_lab::runtime::NeumaierRollingYin<
#if TEST_TWOSUM
    dsp_lab::runtime::RollingYinBackend::neon4TwoSum,
#elif TEST_SOA
    dsp_lab::runtime::RollingYinBackend::neon4SoA,
#else
    dsp_lab::runtime::RollingYinBackend::neon4,
#endif
    TEST_DEFERRED ? dsp_lab::runtime::RollingYinLagUpdate::deferred8
                  : dsp_lab::runtime::RollingYinLagUpdate::eager>;
using dsp_lab::runtime::RollingYinConfig;
using dsp_lab::runtime::RollingYinResult;
constexpr double pi = 3.1415926535897932384626433832795;
bool trackingAllocations = false;
std::size_t allocations = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
void near(double actual, long double expected, double absolute, double relative, const char* message) {
    const long double error = std::fabs(static_cast<long double>(actual) - expected);
    if (!std::isfinite(actual) || error > absolute + relative * std::fabs(expected)) {
        std::fprintf(stderr, "FAIL: %s: actual %.17g expected %.21Lg error %.9Lg\n",
                     message, actual, expected, error);
        std::exit(1);
    }
}
RollingYinConfig smallConfig(std::size_t cadence=1) {
    RollingYinConfig c;
    c.sampleRate=8000.;c.minHz=125.;c.maxHz=1000.;
    c.windowSamples=31;c.threshold=.15;c.silenceRms=1e-8;c.estimateCadence=cadence;
    return c;
}
std::uint32_t nextRandom(std::uint32_t& state) {
    state ^= state << 13;state ^= state >> 17;state ^= state << 5;
    return state;
}
double noise(std::uint32_t& state) {
    return (static_cast<double>(nextRandom(state)) / 4294967296. - .5) * .4;
}

// Deliberately nonincremental newest-W-pair oracle, independent of ring layout.
struct Batch {
    std::vector<long double> difference, normalized;
    long double rms=0;
    bool voiced=false;
    double frequency=0,period=0,confidence=0;
};
Batch batch(const std::vector<double>& history, const RollingYinConfig& c) {
    const auto low=static_cast<std::size_t>(std::ceil(c.sampleRate/c.maxHz));
    const auto high=static_cast<std::size_t>(std::floor(c.sampleRate/c.minHz));
    check(history.size()>=c.windowSamples+high+1,"batch oracle receives complete history");
    Batch b;
    b.difference.assign(high+2,0.);b.normalized.assign(high+2,1.);
    const auto n=history.size()-1;
    long double energy=0;
    for(std::size_t j=0;j<c.windowSamples;++j) {
        const long double newest=history[n-j];energy+=newest*newest;
    }
    b.rms=std::sqrt(energy/c.windowSamples);
    long double accumulated=0;
    for(std::size_t lag=1;lag<=high+1;++lag) {
        long double difference=0;
        for(std::size_t j=0;j<c.windowSamples;++j) {
            const long double delta=static_cast<long double>(history[n-j])-history[n-j-lag];
            difference+=delta*delta;
        }
        b.difference[lag]=difference;
        accumulated+=difference;
        b.normalized[lag]=accumulated>0 ? lag*difference/accumulated : 1.;
    }
    if(b.rms<=c.silenceRms)return b;
    for(std::size_t lag=low;lag<=high;++lag) {
        const long double center=b.normalized[lag];
        if(center<c.threshold && center<b.normalized[lag-1] && center<=b.normalized[lag+1]) {
            const long double left=b.normalized[lag-1],right=b.normalized[lag+1];
            const long double curve=left-2*center+right;
            const long double offset=curve>0 ? .5L*(left-right)/curve : 0.;
            b.period=std::clamp(static_cast<double>(lag+std::clamp(offset,-.5L,.5L)),
                                c.sampleRate/c.maxHz,c.sampleRate/c.minHz);
            b.frequency=c.sampleRate/b.period;
            b.confidence=std::clamp(1-static_cast<double>(center),0.,1.);
            b.voiced=true;break;
        }
    }
    return b;
}
void compareBatch(RollingYin& yin,const std::vector<double>& history,const RollingYinConfig& c,bool estimate) {
    const Batch b=batch(history,c);
    for(std::size_t lag=1;lag<=yin.maximumLag()+1;++lag) {
        near(yin.differenceAtLag(lag),b.difference[lag],2e-12,2e-12,"rolling difference matches explicit batch pairs");
        if(estimate)near(yin.normalizedDifferenceAtLag(lag),b.normalized[lag],2e-10,2e-10,"normalized curve matches explicit batch CMND");
    }
    if(!estimate)return;
    const auto& result=yin.result();
    near(result.rms,b.rms,2e-12,2e-12,"RMS uses newest comparison window");
    check(result.voiced==b.voiced,"voicing matches independent batch YIN decision");
    near(result.frequencyHz,b.frequency,2e-8,2e-10,"selected pitch matches batch first minimum and interpolation");
    near(result.periodSamples,b.period,2e-8,2e-10,"selected period matches batch interpolation");
    near(result.confidence,b.confidence,2e-10,2e-10,"confidence is one minus selected normalized difference");
}

void configuration() {
    RollingYin yin;
    check(!yin.prepared() && !yin.ready(),"default instance is unprepared and unready");
    const auto before=yin.push(.1);
    check(!before.ready && !before.voiced,"unprepared push cannot claim a pitch");
    auto c=smallConfig();yin.prepare(c);
    check(yin.prepared() && !yin.ready(),"prepare has no invented audio history");
    check(yin.minimumLag()==8 && yin.maximumLag()==64,"frequency bounds map to ceil/floor lag bounds");
    check(yin.requiredHistorySamples()==96,"history includes comparison window and interpolation right neighbor");
    check(std::isnan(yin.differenceAtLag(1)) && std::isnan(yin.normalizedDifferenceAtLag(1)),"unwritten history has no difference evidence");
    for(std::size_t n=1;n<yin.requiredHistorySamples();++n) {
        auto result=yin.push(.2*std::sin(2*pi*250*n/c.sampleRate));
        check(!result.ready && !result.voiced && !result.updated,"partial history never publishes an estimate");
        check(result.samplesSeen==n,"accepted samples counted before readiness");
    }
    const auto first=yin.push(.1);
    check(first.ready && first.updated,"first estimate occurs exactly on complete history");
    check(first.estimateSample==yin.requiredHistorySamples(),"first estimate names its actual sample count");
    check(std::isnan(yin.differenceAtLag(yin.maximumLag()+2)),"invalid lag does not expose stale storage");
    const auto retained=yin.result();
    const double retainedDifference=yin.differenceAtLag(1);
    for(int kind=0;kind<13;++kind) {
        auto invalid=c;
        switch(kind) {
            case 0:invalid.sampleRate=0;break;
            case 1:invalid.sampleRate=std::numeric_limits<double>::quiet_NaN();break;
            case 2:invalid.minHz=0;break;
            case 3:invalid.maxHz=invalid.minHz;break;
            case 4:invalid.maxHz=invalid.sampleRate;break;
            case 5:invalid.windowSamples=0;break;
            case 6:invalid.estimateCadence=0;break;
            case 7:invalid.threshold=-.1;break;
            case 8:invalid.silenceRms=-1;break;
            case 9:invalid.threshold=std::numeric_limits<double>::quiet_NaN();break;
            case 10:invalid.threshold=1;break;
            case 11:invalid.silenceRms=std::numeric_limits<double>::infinity();break;
            case 12:invalid.windowSamples=1;break;
        }
        bool rejected=false;
        try {yin.prepare(invalid);}catch(const std::invalid_argument&){rejected=true;}
        check(rejected,"invalid configuration rejected during setup");
        check(yin.ready()==retained.ready && yin.result().samplesSeen==retained.samplesSeen &&
              yin.differenceAtLag(1)==retainedDifference && yin.requiredHistorySamples()==96,
              "rejected prepare preserves previous configuration and evidence");
    }
    bool hugeRejected=false;
    try {auto huge=c;huge.windowSamples=std::numeric_limits<std::size_t>::max();RollingYin bad;bad.prepare(huge);}
    catch(const std::length_error&){hugeRejected=true;}
    catch(const std::invalid_argument&){hugeRejected=true;}
    check(hugeRejected,"history size overflow rejected before allocation");
}
void oracle() {
    auto c=smallConfig(7);RollingYin yin;yin.prepare(c);
    std::vector<double> history;history.reserve(15000);
    std::uint32_t random=0xa5a5b66b;
    for(int n=0;n<15000;++n) {
        // DC, two incommensurate tones and changing noise exercise every ring phase.
        const double x=.13+.19*std::sin(2*pi*287.5*n/c.sampleRate)+.07*std::cos(.093*n)+noise(random);
        history.push_back(x);const auto result=yin.push(x);
        if(result.ready && (result.updated || n%29==0))compareBatch(yin,history,c,result.updated);
    }
    c.threshold=.5;yin.prepare(c);history.clear();
    for(int n=0;n<2000;++n) {
        const double x=.2*std::sin(2*pi*250*n/c.sampleRate)+.08*std::sin(2*pi*500*n/c.sampleRate);
        history.push_back(x);const auto result=yin.push(x);
        if(result.updated)compareBatch(yin,history,c,true);
    }
    c.sampleRate=8000;c.minHz=2000;c.maxHz=4000;c.windowSamples=2;c.estimateCadence=1;
    yin.prepare(c);history.clear();
    for(int n=0;n<200;++n) {
        const double x=(n%3-1)*.125;
        history.push_back(x);const auto result=yin.push(x);
        if(result.ready)compareBatch(yin,history,c,true);
    }
}
void reset() {
    auto c=smallConfig();RollingYin yin;yin.prepare(c);
    for(int n=0;n<1000;++n)yin.push(.2*std::sin(2*pi*250*n/c.sampleRate));
    check(yin.ready() && yin.result().voiced,"positive periodic control becomes voiced");
    yin.reset();
    check(yin.prepared() && !yin.ready() && yin.result().samplesSeen==0,"reset retains configuration but clears all evidence");
    check(!yin.result().voiced && std::isnan(yin.differenceAtLag(1)),"reset cannot retain old voiced state or difference");
    for(double invalid:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),1e300}) {
        for(int n=0;n<120;++n)yin.push(.1);
        const auto result=yin.push(invalid);
        check(!result.ready && !result.voiced && result.samplesSeen==0,"nonfinite and square-unsafe samples reset and are discarded");
        check(yin.push(.2).samplesSeen==1,"next finite sample starts fresh history");
    }
    c.sampleRate=44100;c.minHz=80;c.maxHz=1200;c.windowSamples=512;yin.prepare(c);
    check(!yin.ready() && yin.result().samplesSeen==0,"rate change via prepare clears old-rate history");
    check(yin.minimumLag()==37 && yin.maximumLag()==551,"rate change recomputes lag limits");
    for(int n=0;n<5000;++n)yin.push(.2*std::sin(2*pi*220*n/c.sampleRate));
    check(yin.result().voiced,"reprepared tracker can acquire new-rate tone");
    near(yin.result().frequencyHz,220.,.1,0.,"rate change uses new physical rate");
    yin.reset();
    for(int n=0;n<5000;++n)yin.push(0.);
    check(yin.ready() && !yin.result().voiced && yin.result().frequencyHz==0,"silence is ready but unvoiced");
    yin.reset();
    for(int n=0;n<5000;++n)yin.push(.25);
    check(!yin.result().voiced && yin.result().frequencyHz==0 && yin.result().periodSamples==0 && yin.result().confidence==0,"nonzero constant has no periodicity claim");
    near(yin.result().rms,.25,1e-14,0,"constant RMS remains raw amplitude");
}
bool sameResult(const RollingYinResult& a,const RollingYinResult& b) {
    return a.ready==b.ready && a.voiced==b.voiced && a.updated==b.updated &&
        a.frequencyHz==b.frequencyHz && a.periodSamples==b.periodSamples &&
        a.confidence==b.confidence && a.rms==b.rms && a.samplesSeen==b.samplesSeen &&
        a.estimateSample==b.estimateSample;
}
void moves() {
    static_assert(!std::is_copy_constructible<RollingYin>::value,"prepared ownership cannot copy implicitly");
    static_assert(!std::is_copy_assignable<RollingYin>::value,"prepared ownership cannot copy implicitly");
    static_assert(std::is_nothrow_move_constructible<RollingYin>::value,"setup move construction is noexcept");
    static_assert(std::is_nothrow_move_assignable<RollingYin>::value,"setup move assignment is noexcept");
    const auto c=smallConfig(3);RollingYin source,reference;source.prepare(c);reference.prepare(c);
    for(int n=0;n<1000;++n) {
        const double x=.2*std::sin(.15*n);
        source.push(x);reference.push(x);
    }
    RollingYin destination(std::move(source));
    check(sameResult(destination.result(),reference.result()),"move constructor retains prepared estimate and history");
    check(!source.prepared() && !source.ready() && source.requiredHistorySamples()==0 &&
          source.push(.2).samplesSeen==0 && !source.result().voiced,
          "moved-from source is safe default/unprepared with no-op push");
    check(std::isnan(source.differenceAtLag(1)),"moved-from source exposes no stale difference evidence");
    for(int n=1000;n<1200;++n) {
        const double x=.2*std::sin(.15*n);
        check(sameResult(destination.push(x),reference.push(x)),"moved destination continues exact prior stream");
    }
    RollingYin assigned;assigned.prepare(smallConfig(17));
    for(int n=0;n<100;++n)assigned.push(.3);
    assigned=std::move(destination);
    check(!destination.prepared() && !destination.ready() && destination.push(.3).samplesSeen==0,
          "move assignment leaves old source safe to push");
    check(sameResult(assigned.result(),reference.result()),"move assignment replaces old destination state completely");
    for(int n=1200;n<1400;++n) {
        const double x=.2*std::sin(.15*n);
        check(sameResult(assigned.push(x),reference.push(x)),"move-assigned destination preserves ongoing recurrence");
    }
    const auto before=assigned.result();RollingYin& alias=assigned;assigned=std::move(alias);
    check(sameResult(assigned.result(),before),"self move safely retains state");
    source.prepare(c);
    check(source.prepared() && !source.ready() && source.push(.1).samplesSeen==1,
          "moved-from object can prepare a new independent stream");
}
void cadence() {
    const auto c=smallConfig(17);RollingYin reference;reference.prepare(c);
    std::vector<double> input(5000);std::vector<RollingYinResult> expected;expected.reserve(input.size());
    for(std::size_t n=0;n<input.size();++n) {
        input[n]=.2*std::sin(2*pi*275*n/c.sampleRate);
        const auto result=reference.push(input[n]);expected.push_back(result);
        const bool shouldUpdate=n+1>=reference.requiredHistorySamples() &&
            (n+1-reference.requiredHistorySamples())%c.estimateCadence==0;
        check(result.updated==shouldUpdate,"estimate cadence starts at readiness then uses explicit sample interval");
        if(shouldUpdate)check(result.estimateSample==n+1,"estimate timestamp is callback independent");
    }
    for(std::size_t callback:{std::size_t(1),std::size_t(37),std::size_t(128),std::size_t(511)}) {
        RollingYin partitioned;partitioned.prepare(c);
        for(std::size_t start=0;start<input.size();start+=callback) {
            for(std::size_t n=start;n<std::min(input.size(),start+callback);++n)
                check(sameResult(partitioned.push(input[n]),expected[n]),"all result fields are bit-identical across callback partitions");
        }
        for(std::size_t lag=1;lag<=reference.maximumLag()+1;++lag) {
            check(reference.differenceAtLag(lag)==partitioned.differenceAtLag(lag),"difference state partition invariant");
            check(reference.normalizedDifferenceAtLag(lag)==partitioned.normalizedDifferenceAtLag(lag),"last estimate curve partition invariant");
        }
    }
}
void signals() {
    RollingYinConfig c;c.sampleRate=48000;c.minHz=65;c.maxHz=1000;c.windowSamples=1024;c.estimateCadence=64;
    RollingYin yin;
    for(double frequency:{80.,110.,220.,440.,880.}) {
        yin.prepare(c);
        for(int n=0;n<12000;++n)yin.push(.2*std::sin(2*pi*frequency*n/c.sampleRate));
        check(yin.result().voiced,"representative pure tone is voiced");
        near(yin.result().frequencyHz,frequency,.15,0,"representative pure tone frequency");
    }
    yin.prepare(c);
    for(int n=0;n<16000;++n) {
        double value=0;
        // No110Hz component; harmonic support is660..9900Hz, entirely in600Hz..10kHz.
        for(int k=6;k<=90;++k)value+=.12/k*std::sin(2*pi*(110*k)*n/c.sampleRate+.17*k);
        yin.push(value);
    }
    check(yin.result().voiced,"missing fundamental harmonic train remains periodic");
    near(yin.result().frequencyHz,110.,.15,0,"high-band harmonics support110Hz missing-fundamental estimate");
    yin.prepare(c);
    for(int n=0;n<12000;++n)yin.push(.2*std::sin(2*pi*110*n/c.sampleRate));
    check(yin.result().voiced,"octave-change source acquired");
    for(int n=0;n<12000;++n)yin.push(.2*std::sin(2*pi*220*n/c.sampleRate));
    check(yin.result().voiced,"octave-change destination reacquired");
    near(yin.result().frequencyHz,220.,.15,0,"octave step does not retain old pitch after its analysis history leaves");
    yin.prepare(c);std::uint32_t random=0x713bba09;
    for(int n=0;n<16000;++n)yin.push(noise(random));
    check(!yin.result().voiced && yin.result().frequencyHz==0,"deterministic broadband noise has no threshold minimum");
}
void drift() {
    auto c=smallConfig(13);c.windowSamples=127;c.silenceRms=1e-14;
    RollingYin yin;yin.prepare(c);std::vector<double> history;history.reserve(150000);
    for(int n=0;n<150000;++n) {
        double value;
        if(n<50000)value=.8*std::sin(.171*n)+.13*std::cos(.071*n);
        else if(n<100000)value=.25+1e-10*std::sin(2*pi*250*n/c.sampleRate);
        else value=.25;
        history.push_back(value);const auto result=yin.push(value);
        if(n>50300 && n<100000 && n%997==0) {
            const Batch expected=batch(history,c);
            for(std::size_t lag=1;lag<=yin.maximumLag()+1;++lag)
                near(yin.differenceAtLag(lag),expected.difference[lag],2e-25,2e-6,"tiny AC differences survive large-history cancellation without residual drift");
        }
        if(n>100300 && n%997==0) {
            for(std::size_t lag=1;lag<=yin.maximumLag()+1;++lag)
                near(yin.differenceAtLag(lag),0.,2e-25,0,"constant tail returns mathematical zero difference after long run");
            if(result.updated)check(!result.voiced,"cancellation residue cannot turn constant tail into voiced input");
        }
    }
    check(!yin.result().voiced,"long constant tail remains unvoiced");
}
void allocation() {
    RollingYin yin;yin.prepare(smallConfig(7));
    trackingAllocations=true;void* control=::operator new(8);trackingAllocations=false;
    ::operator delete(control);check(allocations==1,"allocation hook observes deliberate positive control");allocations=0;
    volatile double consumed=0;
    trackingAllocations=true;
    for(int n=0;n<10000;++n) {
        auto result=yin.push(.2*std::sin(.15*n));consumed+=result.frequencyHz;
        if(n%1000==999)yin.reset();
        if(yin.ready())consumed+=yin.differenceAtLag(1)+yin.normalizedDifferenceAtLag(1);
    }
    trackingAllocations=false;
    check(allocations==0 && std::isfinite(consumed),"prepared push, query and reset allocate no storage");
}
} // namespace

#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_PITCH_NOINLINE __attribute__((noinline))
#else
#define DSP_LAB_PITCH_NOINLINE
#endif
DSP_LAB_PITCH_NOINLINE void* operator new(std::size_t size) {
    if(trackingAllocations)++allocations;
    if(void* pointer=std::malloc(size?size:1))return pointer;
    throw std::bad_alloc();
}
DSP_LAB_PITCH_NOINLINE void* operator new[](std::size_t size){return ::operator new(size);}
DSP_LAB_PITCH_NOINLINE void operator delete(void* pointer) noexcept{std::free(pointer);}
DSP_LAB_PITCH_NOINLINE void operator delete[](void* pointer) noexcept{std::free(pointer);}
DSP_LAB_PITCH_NOINLINE void operator delete(void* pointer,std::size_t) noexcept{std::free(pointer);}
DSP_LAB_PITCH_NOINLINE void operator delete[](void* pointer,std::size_t) noexcept{std::free(pointer);}

int main(int argc,char** argv) {
    struct Contract {const char* name;void(*run)();};
    const Contract contracts[]={{"configuration",configuration},{"oracle",oracle},{"reset",reset},{"cadence",cadence},{"moves",moves},{"signals",signals},{"drift",drift},{"allocation",allocation}};
    for(const auto& contract:contracts)if(argc==1 || std::strcmp(argv[1],contract.name)==0) {
        contract.run();std::printf("%s passed\n",contract.name);
    }
    std::puts("rolling pitch contracts passed");
}
