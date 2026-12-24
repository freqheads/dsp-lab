#include <dsp_lab/runtime_resampling_float.hpp>
#include <cerrno>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <memory>
#include <type_traits>
#include "allocation_test_attributes.hpp"

namespace rt=dsp_lab::runtime;
using Table=rt::CertifiedFloatPeriodicTable<512>;
using Reader=rt::FloatStoredSincReader<double,64,1024,128>;
static std::size_t checks=0,failures=0,allocations=0;
static bool track=false;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){if(track)++allocations;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p)noexcept{std::free(p);}
#if defined(__cpp_sized_deallocation)
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,std::size_t)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
#endif
static void check(bool okay,const char* what){++checks;if(!okay){if(failures<12)std::fprintf(stderr,"FAIL %s\n",what);++failures;}}
static std::uint64_t bits(double x){std::uint64_t b;std::memcpy(&b,&x,8);return b;}
static float from(std::uint32_t b){float x;std::memcpy(&x,&b,4);return x;}
static void clearFlags(){std::feclearexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
    const std::uint64_t zero=0;__asm__ volatile("msr fpsr, %0"::"r"(zero));
#endif
}
static std::uint64_t rawFlags(){
#if defined(__aarch64__)
    std::uint64_t flags;__asm__ volatile("mrs %0, fpsr":"=r"(flags));return flags;
#else
    return std::uint64_t(std::fetestexcept(FE_ALL_EXCEPT));
#endif
}
static void ownerTests(){
    static_assert(!std::is_copy_constructible_v<Table>&&!std::is_move_constructible_v<Table>);
    Table t;check(!t.borrow().valid(),"empty");
    check(t.beginWrite(2)&&t.append(.25f),"begin");check(!t.borrow().valid(),"incomplete");
    check(t.append(-.5f),"complete");auto b=t.borrow();check(b.valid()&&b.size()==2&&b.nonzeroNormal(),"proof");
    check(!t.beginWrite(0)&&!t.beginWrite(513)&&b.valid(),"invalid begin preserves");
    check(t.beginWrite(1)&&!b.valid()&&t.append(0.f),"stale");
    check(t.borrow().valid()&&!t.borrow().nonzeroNormal(),"zero not certified");
    b=t.borrow();t.reset();check(!b.valid()&&!t.borrow().valid(),"reset invalidates");
    rt::CertifiedFloatPeriodicTable<2,std::uint8_t> small;
    for(int i=0;i<260;++i){check(small.beginWrite(1)&&small.append(.125f),"exhaustion stores");}
    check(small.certificationExhausted()&&!small.borrow().valid()&&small.size()==1&&small.data()[0]==.125f,"exhaustion fallback data");
    constexpr std::uint32_t boundary[]={0,0x80000000U,1,0x007fffffU,0x00800000U,0x00800001U,
        0x3f000000U,0x7afffffeU,0x7affffffU,0x7b000000U,0x7f7fffffU,0x7f800000U,0x7fc12345U};
    for(auto mag:boundary)for(auto sign:{0U,0x80000000U}){
        const auto raw=mag|sign;const float v=from(raw);check(t.beginWrite(1)&&t.append(v),"boundary stores");
        auto borrow=t.borrow();const auto m=raw&0x7fffffffU;
        check(borrow.nonzeroNormal()==(m>=0x00800000U&&m<0x7f800000U),"exact normal domain");
        check(borrow.maximumMagnitudeBits()==m,"exact magnitude bits");
        const bool old=double(v)>=0.?double(v)>=double(std::numeric_limits<float>::min())&&double(v)<=double(std::numeric_limits<float>::max())/512.:
            -double(v)>=double(std::numeric_limits<float>::min())&&-double(v)<=double(std::numeric_limits<float>::max())/512.;
        check((borrow.nonzeroNormal()&&borrow.maximumMagnitudeBits()<=0x7affffffU)==old,"legacy scalar eligibility");
#if defined(__aarch64__)
        const auto vb=vdupq_n_f32(v);const auto mb=vandq_u32(vreinterpretq_u32_f32(vb),vdupq_n_u32(0x7fffffffU));
        const bool old4=vminvq_u32(vandq_u32(vcgeq_u32(mb,vdupq_n_u32(0x00800000U)),vcleq_u32(mb,vdupq_n_u32(0x7affffffU))))==0xffffffffU;
        check((borrow.nonzeroNormal()&&borrow.maximumMagnitudeBits()<=0x7affffffU)==old4,"legacy SIMD eligibility");
#endif
    }
}
template<rt::SincMixedBackend Backend>
static void reads(Reader& reader){
    auto view=reader.withCoordinatePolicies<rt::SincGeometryPolicy::exactIntegerWhenAvailable,rt::SincPeriodicWrapPolicy::skipWrappedNormal>();
    Table a,b;
    for(const std::size_t n:{1,2,3,7,16,63,64,65,127,256,512})for(int shape=0;shape<12;++shape){
        check(a.beginWrite(n)&&b.beginWrite(n),"table begin");
        for(std::size_t i=0;i<n;++i){
            float x=float(.17+.11*std::sin(double(i)*.317)),y=float(.31+.19*std::cos(double(i)*.23));
            if(shape==1)y=0.f;
            if(shape==2)y=-x;
            if(shape==3)y=1.e-35f;
            if(shape==4){x=(i%2)?-.25f:.25f;y=-x;}
            if(shape==5&&i==n/2)x=from(1);
            if(shape==6&&i==n/2)y=from(0x7fc12345U);
            if(shape==7&&i==n/2)y=from(0x7b000000U);
            if(shape==8&&i==0)x=-0.f;
            if(shape==9){x=from(0x00800000U);y=-x;}
            if(shape==10){x=from(0x7affffffU);y=-x;}
            if(shape==11&&i==n-1)y=std::numeric_limits<float>::infinity();
            check(a.append(x)&&b.append(y),"append both");
        }
        const std::array<const Table*,2> tables{&a,&b};
        for(int k=-7;k<=29;++k){
            const double p=double(n)*double(k)/13.;
            std::array<double,2> expected{91.,-73.},actual{91.,-73.};
            clearFlags();errno=17;
            const bool left=view.template readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,Backend>(a.data(),n,p,expected[0]);
            const bool right=view.template readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,Backend>(b.data(),n,p,expected[1]);
            const int oldflags=std::fetestexcept(FE_ALL_EXCEPT),olderrno=errno;const auto oldraw=rawFlags();
            clearFlags();errno=17;track=true;
            const bool got=view.template readCertifiedFloatPeriodicsWithPolicy<rt::SincMixedPrecision::float32Fma,Backend,2>(tables,p,actual);
            track=false;
            check(got==(left&&right),"batch success equivalence");
            if(got){check(bits(actual[0])==bits(expected[0])&&bits(actual[1])==bits(expected[1]),"per-channel exact bits");
                check(std::fetestexcept(FE_ALL_EXCEPT)==oldflags&&errno==olderrno,"standard FP flags/errno");
                check(rawFlags()==oldraw,"raw FPSR flags");}
            else check(actual[0]==91.&&actual[1]==-73.,"both outputs preserved");
        }
    }
    a.beginWrite(1);a.append(.25f);b.beginWrite(1);b.append(.5f);
    for(double p:{std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
        std::array<double,2> out{91.,-73.};
        check(!view.template readCertifiedFloatPeriodicsWithPolicy<rt::SincMixedPrecision::float32Fma,Backend,2>(std::array<const Table*,2>{&a,&b},p,out)&&out[0]==91.&&out[1]==-73.,"nonfinite transaction");
    }
    std::array<double,2> out{91.,-73.};
    check(!view.template readCertifiedFloatPeriodicsWithPolicy<rt::SincMixedPrecision::float32Fma,Backend,2>(std::array<const Table*,2>{&a,nullptr},0.,out)&&out[0]==91.&&out[1]==-73.,"null transaction");
    b.beginWrite(2);b.append(.1f);b.append(.2f);
    check(!view.template readCertifiedFloatPeriodicsWithPolicy<rt::SincMixedPrecision::float32Fma,Backend,2>(std::array<const Table*,2>{&a,&b},0.,out)&&out[0]==91.&&out[1]==-73.,"size transaction");
    b.beginWrite(2);b.append(.1f);
    check(!view.template readCertifiedFloatPeriodicsWithPolicy<rt::SincMixedPrecision::float32Fma,Backend,2>(std::array<const Table*,2>{&a,&b},0.,out)&&out[0]==91.&&out[1]==-73.,"incomplete transaction");
}
int main(){
    auto reader=std::make_unique<Reader>();check(reader->prepare(.45,rt::SincPhaseInterpolation::linear),"prepare");
    const int oldround=std::fegetround();
#if defined(__aarch64__)
    std::uint64_t oldfpcr;__asm__ volatile("mrs %0, fpcr":"=r"(oldfpcr));
#endif
    for(const int round:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO})for(int flush=0;flush<2;++flush){
        std::fesetround(round);
#if defined(__aarch64__)
        std::uint64_t fpcr;__asm__ volatile("mrs %0, fpcr":"=r"(fpcr));fpcr=(fpcr&~(1ULL<<24))|(std::uint64_t(flush)<<24);__asm__ volatile("msr fpcr, %0"::"r"(fpcr));
#else
        (void)flush;
#endif
        ownerTests();reads<rt::SincMixedBackend::portableFma>(*reader);reads<rt::SincMixedBackend::neon4>(*reader);
    }
#if defined(__aarch64__)
    __asm__ volatile("msr fpcr, %0"::"r"(oldfpcr));
#endif
    std::fesetround(oldround);check(allocations==0,"no processing allocation");
    std::printf("{\"checks\":%zu,\"failures\":%zu,\"processing_allocations\":%zu,\"four_roundings\":true,\"FZ_scopes\":2,\"raw_FPSR_successful_reads_compared\":true}\n",checks,failures,allocations);
    return failures?1:0;
}
