// SPDX-License-Identifier: MIT
#include "allocation_test_attributes.hpp"
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace rt=dsp_lab::runtime;
#ifndef TEST_PREPARED_PHASES
#define TEST_PREPARED_PHASES 256
#endif
using Ordinary=rt::FloatStoredSincReader<double,64,1024,TEST_PREPARED_PHASES>;
using Prepared=rt::PreparedFloatDeltaSincReader<double,64,1024,TEST_PREPARED_PHASES>;
using History=rt::CertifiedDelayHistory<float>;
using Table=rt::CertifiedFloatPeriodicTable<512>;
constexpr auto F=rt::SincMixedPrecision::float32Fma;
constexpr auto V=rt::SincMixedBackend::neon4,S=rt::SincMixedBackend::portableFma;
constexpr auto RNE=rt::SincFloatDeltaPolicy::roundToNearestLifetime;
static std::size_t checks=0,comparisons=0,allocations=0;
static bool track=false;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){
    if(track)++allocations;
    if(auto p=std::malloc(n?n:1))return p;
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p)noexcept{::operator delete(p);}
#if defined(__cpp_sized_deallocation)
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,std::size_t)noexcept{::operator delete(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,std::size_t)noexcept{::operator delete[](p);}
#endif
static void checkAt(bool okay,int line){++checks;if(!okay){std::fprintf(stderr,"FAIL line %d\n",line);std::abort();}}
#define check(...) checkAt((__VA_ARGS__),__LINE__)
template<class T>static bool same(T a,T b){return std::memcmp(&a,&b,sizeof(T))==0;}
static float fromBits(std::uint32_t bits){float x;std::memcpy(&x,&bits,4);return x;}
template<class A,class B>static void statuses(bool a,bool b,A x,B y){
    check(a==b&&same(x,y));++comparisons;
}
static void helper(){
    for(const auto pair:std::array<std::array<float,2>,9>{{
            {{0.f,0.f}},{{0.f,-0.f}},{{-0.f,0.f}},{{-0.f,-0.f}},
            {{1.f,1.f}},{{1.f,1.125f}},{{-.25f,.5f}},
            {{0.f,std::numeric_limits<float>::min()}},
            {{std::numeric_limits<float>::max(),0.f}}}}){
        float out=19.f;check(rt::prepareFloatNormalOrZeroDelta(pair[0],pair[1],out));
        const float expected=pair[1]-pair[0];check(same(out,expected));
    }
    for(const auto pair:std::array<std::array<float,2>,7>{{
            {{fromBits(1),0.f}},{{0.f,fromBits(0x007fffffU)}},
            {{fromBits(0x00800000U),fromBits(0x00800001U)}},
            {{-std::numeric_limits<float>::max(),std::numeric_limits<float>::max()}},
            {{0.f,std::numeric_limits<float>::infinity()}},
            {{fromBits(0x7fc01234U),0.f}},{{fromBits(0x7f801234U),0.f}}}}){
        float out=19.f;check(!rt::prepareFloatNormalOrZeroDelta(pair[0],pair[1],out)&&out==19.f);
    }
}
template<rt::SincMixedBackend Backend,class Original,class Candidate>
static void reads(const Original& ordinary,const Candidate& prepared){
    for(const std::size_t capacity:{66u,67u,95u,128u,129u,257u}){
        rt::DelayLine<float> a(0.f),b(0.f);rt::DelayLine<double> d(0.);
        a.prepare(capacity);b.prepare(capacity+3);d.prepare(capacity);
        for(std::size_t cursor=0;cursor<capacity+3;++cursor){
            const float x=float(.25+.13*std::sin(double(cursor)*.731));
            a.write(x);b.write(-x);d.write(double(x));
        }
        for(std::size_t cursor=0;cursor<capacity;++cursor){
            const float x=float(.25+.13*std::sin(double(cursor)*.117));
            a.write(x);b.write(-x);d.write(double(x));
            for(const double fraction:{0.,.00048828125,.123456789,.5,.9990234375,std::nextafter(1.,0.)}){
                const double age=32.+fraction;
                double x1=123.,y1=x1,x2=x1,y2=x1;
                const bool first=ordinary.template readHistoryWithPolicy<F,Backend>(a,capacity,age,x1);
                const bool second=prepared.template readHistoryWithPolicy<F,Backend>(a,capacity,age,y1);
                statuses(first,second,x1,y1);
                const bool ok1=ordinary.template readHistoryWithPolicy<F,Backend>(d,capacity,age,x2);
                const bool ok2=prepared.template readHistoryWithPolicy<F,Backend>(d,capacity,age,y2);
                statuses(ok1,ok2,x2,y2);
                std::array<double,2> old{123.,456.},next=old;
                const bool left=ordinary.template readHistoriesWithPolicy<F,Backend,2>(
                    {&a,&b},{capacity,capacity+3},age,old);
                const bool right=prepared.template readHistoriesWithPolicy<F,Backend,2>(
                    {&a,&b},{capacity,capacity+3},age,next);
                check(left==right&&same(old[0],next[0])&&same(old[1],next[1]));
            }
        }
    }
    for(const std::size_t size:{1u,2u,3u,7u,63u,64u,65u,257u}){
        std::array<float,257> table{};std::array<double,257> promoted{};
        for(std::size_t i=0;i<size;++i){table[i]=float(.25+.13*std::sin(double(i)*.173));promoted[i]=double(table[i]);}
        for(std::size_t p=0;p<=1024;++p)for(const double offset:{0.,.5}){
            const double position=40.+(double(p)+offset)/1024.;
            double a=123.,b=a,c=a,d=a;
            const bool aa=ordinary.template readPeriodicWithPolicy<F,Backend>(table.data(),size,position,a);
            const bool bb=prepared.template readPeriodicWithPolicy<F,Backend>(table.data(),size,position,b);
            statuses(aa,bb,a,b);
            const bool cc=ordinary.template readPeriodicWithPolicy<F,Backend>(promoted.data(),size,position,c);
            const bool dd=prepared.template readPeriodicWithPolicy<F,Backend>(promoted.data(),size,position,d);
            statuses(cc,dd,c,d);
        }
        for(float fault:{0.f,-0.f,fromBits(1),fromBits(0x00800000U),
                std::numeric_limits<float>::max(),std::numeric_limits<float>::infinity(),
                fromBits(0x7fc01234U),fromBits(0x7f801234U)}){
            table[size/2]=fault;
            for(const double position:{-1.e8,-.125,0.,.125,1.e8}){
                double a=123.,b=a;
                const bool aa=ordinary.template readPeriodicWithPolicy<F,Backend>(table.data(),size,position,a);
                const bool bb=prepared.template readPeriodicWithPolicy<F,Backend>(table.data(),size,position,b);
                statuses(aa,bb,a,b);
            }
        }
    }
    History a,b;check(a.prepare(129,8.f)&&b.prepare(131,8.f));
    for(unsigned i=0;i<131;++i){check(a.write(.125f)&&b.write(-.25f));}
    for(const double age:{32.,32.125,40.123456789,96.99999}){
        std::array<double,2>x{123.,456.},y=x;
        const std::array<const History*,2> histories{&a,&b};
        const bool aa=ordinary.template readCertifiedFloatHistoriesWithPolicy<F,Backend,2>(histories,age,x);
        const bool bb=prepared.template readCertifiedFloatHistoriesWithPolicy<F,Backend,2>(histories,age,y);
        check(aa==bb&&same(x[0],y[0])&&same(x[1],y[1]));
        check(a.activeBorrows()==0&&b.activeBorrows()==0);
    }
    double singleOld=123.,singleNext=singleOld;
    const bool singleA=ordinary.template readCertifiedFloatHistoryWithPolicy<F,Backend>(a,40.125,singleOld);
    const bool singleB=prepared.template readCertifiedFloatHistoryWithPolicy<F,Backend>(a,40.125,singleNext);
    statuses(singleA,singleB,singleOld,singleNext);
    rt::DelayLine<double> d1(0.),d2(0.);d1.prepare(129);d2.prepare(131);
    for(unsigned i=0;i<131;++i){d1.write(.125);d2.write(-.25);}
    std::array<double,2> doublesOld{123.,456.},doublesNext=doublesOld;
    const bool doubleA=ordinary.template readHistoriesWithPolicy<F,Backend,2>({&d1,&d2},{129,131},40.125,doublesOld);
    const bool doubleB=prepared.template readHistoriesWithPolicy<F,Backend,2>({&d1,&d2},{129,131},40.125,doublesNext);
    check(doubleA==doubleB&&same(doublesOld[0],doublesNext[0])&&same(doublesOld[1],doublesNext[1]));
    double strictA=123.,strictB=strictA;
    const bool strictOld=ordinary.readHistory(a.underlying(),129,40.125,strictA);
    const bool strictNext=prepared.readHistory(a.underlying(),129,40.125,strictB);
    statuses(strictOld,strictNext,strictA,strictB);
    Table c,d;check(c.beginWrite(257)&&d.beginWrite(257));
    for(unsigned i=0;i<257;++i){check(c.append(.125f)&&d.append(-.25f));}
    const std::array<const Table*,2> tables{&c,&d};
    for(const double position:{-1000.125,-.125,0.,.125,256.999999}){
        std::array<double,2>x{123.,456.},y=x;
        const bool aa=ordinary.template readCertifiedFloatPeriodicsWithPolicy<F,Backend,2>(tables,position,x);
        const bool bb=prepared.template readCertifiedFloatPeriodicsWithPolicy<F,Backend,2>(tables,position,y);
        check(aa==bb&&same(x[0],y[0])&&same(x[1],y[1]));
    }
    std::array<double,2>x{123.,456.},y=x;
    check(!prepared.template readCertifiedFloatHistoriesWithPolicy<F,Backend,2>(
        std::array<const History*,2>{&a,nullptr},40.125,x));
    check(x==y);
    double out=123.;
    check(!prepared.template readPeriodicWithPolicy<F,Backend>(static_cast<const float*>(nullptr),2,0.,out)&&out==123.);
    for(double position:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})
        check(!prepared.template readPeriodicWithPolicy<F,Backend>(c.data(),257,position,out)&&out==123.);
}
int main(){
    check(std::fegetround()==FE_TONEAREST);helper();
    static_assert(std::is_trivially_copyable_v<Ordinary>);
    static_assert(std::is_trivially_copyable_v<Prepared>);
    static_assert(Prepared::preparedDeltaBytes==TEST_PREPARED_PHASES*64*sizeof(float));
    auto ordinary=std::make_unique<Ordinary>();auto prepared=std::make_unique<Prepared>();
    for(const auto interpolation:{rt::SincPhaseInterpolation::linear,rt::SincPhaseInterpolation::nearest})
        for(const double cutoff:{1.,.63,.01}){
            check(ordinary->prepare(cutoff,interpolation)&&prepared->prepare(cutoff,interpolation,RNE));
            const bool eligible=TEST_PREPARED_PHASES==1024||interpolation==rt::SincPhaseInterpolation::linear;
            check(prepared->preparedFloatDeltasReady()==eligible);
            reads<S>(*ordinary,*prepared);reads<V>(*ordinary,*prepared);
            const auto a=ordinary->template withCoordinatePolicies<rt::SincGeometryPolicy::exactIntegerWhenAvailable,rt::SincPeriodicWrapPolicy::skipWrappedNormal>();
            const auto b=prepared->template withCoordinatePolicies<rt::SincGeometryPolicy::exactIntegerWhenAvailable,rt::SincPeriodicWrapPolicy::skipWrappedNormal>();
            reads<S>(a,b);reads<V>(a,b);
        }
    check(prepared->prepare(1.,rt::SincPhaseInterpolation::linear,RNE));
    std::array<float,257> table{};table.fill(.25f);
    double before=123.;check(prepared->template readPeriodicWithPolicy<F,V>(table.data(),257,40.125,before));
    check(!prepared->prepare(0.,rt::SincPhaseInterpolation::linear,RNE));
    check(!prepared->prepare(.5,rt::SincPhaseInterpolation::linear,static_cast<rt::SincFloatDeltaPolicy>(999)));
    double after=123.;check(prepared->template readPeriodicWithPolicy<F,V>(table.data(),257,40.125,after)&&same(before,after));
    auto copy=std::make_unique<Prepared>(*prepared);auto moved=std::make_unique<Prepared>(std::move(*copy));
    check(prepared->prepare(.01,rt::SincPhaseInterpolation::nearest,RNE));
    check(ordinary->prepare(1.,rt::SincPhaseInterpolation::linear));
    track=true;
    for(unsigned i=0;i<4096;++i){
        double expected=123.;const double position=double(i)*.731+.123;
        const bool aa=ordinary->template readPeriodicWithPolicy<F,V>(table.data(),257,position,expected);
        const bool bb=moved->template readPeriodicWithPolicy<F,V>(table.data(),257,position,after);
        statuses(aa,bb,expected,after);
    }
    track=false;check(allocations==0);
#if defined(__aarch64__)
    std::uint64_t fpcr;__asm__ __volatile__("mrs %0, fpcr":"=r"(fpcr));
    for(const std::uint64_t mode:{fpcr&~(std::uint64_t(1)<<24),fpcr|(std::uint64_t(1)<<24)}){
        __asm__ __volatile__("msr fpcr, %0"::"r"(mode));
        helper();
        check(prepared->prepare(.63,rt::SincPhaseInterpolation::linear,RNE));
        check(ordinary->prepare(.63,rt::SincPhaseInterpolation::linear));
        check(prepared->preparedFloatDeltasReady());
        for(unsigned i=0;i<1024;++i){
            double a=123.,b=a;const double position=double(i)/1024.+.123;
            const bool aa=ordinary->template readPeriodicWithPolicy<F,V>(table.data(),257,position,a);
            const bool bb=prepared->template readPeriodicWithPolicy<F,V>(table.data(),257,position,b);
            statuses(aa,bb,a,b);
        }
    }
    __asm__ __volatile__("msr fpcr, %0"::"r"(fpcr));
#endif
    // Unsupported preparation modes decline slopes. Processing then uses the
    // original per-read subtraction, rather than claiming arbitrary-mode parity
    // for a bank prepared under a different mode.
    for(const int mode:{FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){
        check(std::fesetround(mode)==0);
        check(ordinary->prepare(.63,rt::SincPhaseInterpolation::linear));
        check(prepared->prepare(.63,rt::SincPhaseInterpolation::linear,RNE));
        check(!prepared->preparedFloatDeltasReady());
        double a=123.,b=a;
        const bool aa=ordinary->template readPeriodicWithPolicy<F,V>(table.data(),257,40.123,a);
        const bool bb=prepared->template readPeriodicWithPolicy<F,V>(table.data(),257,40.123,b);
        statuses(aa,bb,a,b);
    }
    check(std::fesetround(FE_TONEAREST)==0);
    std::printf("{\"checks\":%zu,\"exact_comparisons\":%zu,\"ordinary_bytes\":%zu,\"prepared_bytes\":%zu,\"slope_payload_bytes\":%zu,\"timing\":false}\n",checks,comparisons,sizeof(Ordinary),sizeof(Prepared),Prepared::preparedDeltaBytes);
}
