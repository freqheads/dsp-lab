// Explicit native denormal-control domain checks; no audio or tracker.
#include <dsp_lab/runtime_parabolic_minimum.hpp>
#include <algorithm>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
unsigned checks=0,failures=0,scopes=0;
void check(bool ok){++checks;if(!ok)++failures;}
double encoded(std::uint64_t requested){volatile std::uint64_t source=requested;const std::uint64_t b=source;double x;std::memcpy(&x,&b,8);return x;}
std::uint64_t bits(double x){std::uint64_t b;std::memcpy(&b,&x,8);return b;}
std::uint64_t native(){
#if defined(__aarch64__)
    std::uint64_t x;__asm__ volatile("mrs %0,fpcr":"=r"(x));return x;
#elif defined(__SSE__)
    std::uint32_t x;__asm__ volatile("stmxcsr %0":"=m"(x));return x;
#else
    return 0;
#endif
}
void select(std::uint64_t x){
#if defined(__aarch64__)
    __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(x):"memory");
#elif defined(__SSE__)
    const auto y=std::uint32_t(x);__asm__ volatile("ldmxcsr %0"::"m"(y):"memory");
#else
    (void)x;
#endif
}
std::uint64_t controls(std::uint64_t x){
#if defined(__SSE__) && !defined(__aarch64__)
    return x&~std::uint64_t(63);
#else
    return x;
#endif
}
using namespace dsp_lab::runtime::experimental;
#if defined(_MSC_VER)
#define PARABOLIC_TEST_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define PARABOLIC_TEST_NOINLINE __attribute__((noinline))
#else
#define PARABOLIC_TEST_NOINLINE
#endif
PARABOLIC_TEST_NOINLINE ParabolicMinimumResult observed(double a,double b,double c){
    return refineParabolicMinimum3Point(a,b,c,-.5,.5);
}
PARABOLIC_TEST_NOINLINE double rawQuadratic(double a,double b,double c){
    const double d=a-2.*b+c;
    const double x=std::clamp(.5*(a-c)/d,-.5,.5);
    const double linear=.5*(c-a)*x,quadratic=.5*d*x*x;
    return b+linear+quadratic;
}
void emit(const char* label,const ParabolicMinimumResult& r){
    std::printf("{\"case\":\"%s\",\"usable\":%s,\"refined\":%s,\"status\":%d,\"value_bits_hex\":\"%016llx\",\"offset_bits_hex\":\"%016llx\"}",
        label,r.usable?"true":"false",r.refined()?"true":"false",int(r.status),
        static_cast<unsigned long long>(bits(r.value)),static_cast<unsigned long long>(bits(r.offset)));
}
void run(int flush,int daz,std::uint64_t requested){
    select(requested);++scopes;check(controls(native())==controls(requested));
    volatile double sub=encoded(1),one=1.;volatile double product=sub*one;
    const bool zero=(bits(product)&UINT64_C(0x7fffffffffffffff))==0;
    const bool positiveControl=zero==bool(flush||daz);check(positiveControl);
    std::printf("{\"rounding\":%d,\"flush\":%d,\"daz\":%d,\"positive_control_zero\":%s,\"positive_control_matches\":%s,\"cases\":[",std::fegetround(),flush,daz,zero?"true":"false",positiveControl?"true":"false");
    const double negative=encoded(UINT64_C(0x8000000000000001)),positive=encoded(1);
    const auto center=refineParabolicMinimum3Point(0.,negative,0.,-.5,.5);emit("negative_subnormal_center",center);
    check(!center.usable&&!center.refined()&&center.status==ParabolicMinimumStatus::rawInvalidCenter&&bits(center.value)==bits(negative));
    const auto pcenter=refineParabolicMinimum3Point(0.,positive,0.,-.5,.5);std::putchar(',');emit("positive_subnormal_center",pcenter);
    check(pcenter.usable&&!pcenter.refined()&&pcenter.status==ParabolicMinimumStatus::rawSubnormalInput&&bits(pcenter.value)==bits(positive));
    const auto left=refineParabolicMinimum3Point(negative,.125,1.,-.5,.5);std::putchar(',');emit("negative_subnormal_left",left);
    check(left.usable&&!left.refined()&&left.status==ParabolicMinimumStatus::rawInvalidNeighbors&&bits(left.value)==bits(.125));
    const auto right=refineParabolicMinimum3Point(1.,.125,negative,-.5,.5);std::putchar(',');emit("negative_subnormal_right",right);
    check(right.usable&&!right.refined()&&right.status==ParabolicMinimumStatus::rawInvalidNeighbors&&bits(right.value)==bits(.125));
    const auto pleft=refineParabolicMinimum3Point(positive,.125,1.,-.5,.5);std::putchar(',');emit("positive_subnormal_left",pleft);
    check(pleft.usable&&!pleft.refined()&&pleft.status==ParabolicMinimumStatus::rawSubnormalInput&&bits(pleft.value)==bits(.125));
    const auto pright=refineParabolicMinimum3Point(1.,.125,positive,-.5,.5);std::putchar(',');emit("positive_subnormal_right",pright);
    check(pright.usable&&!pright.refined()&&pright.status==ParabolicMinimumStatus::rawSubnormalInput&&bits(pright.value)==bits(.125));
    const auto reversed=refineParabolicMinimum3Point(1.,.125,1.,positive,negative);std::putchar(',');emit("reversed_subnormal_bounds",reversed);
    check(reversed.usable&&!reversed.refined()&&reversed.status==ParabolicMinimumStatus::rawInvalidBounds);
    const auto singleton=refineParabolicMinimum3Point(1.,.125,1.,positive,positive);std::putchar(',');emit("positive_subnormal_singleton",singleton);
    check(singleton.usable&&!singleton.refined()&&singleton.status==ParabolicMinimumStatus::rawSubnormalInput&&bits(singleton.value)==bits(.125)&&bits(singleton.offset)==0);
    const auto negativeBound=refineParabolicMinimum3Point(1.,.125,1.,negative,0.);std::putchar(',');emit("negative_subnormal_valid_bound",negativeBound);
    check(negativeBound.usable&&!negativeBound.refined()&&negativeBound.status==ParabolicMinimumStatus::rawSubnormalInput&&bits(negativeBound.value)==bits(.125));
    const double tinyA=encoded(UINT64_C(0x0044000000000000)); //10*DBL_MIN, normal.
    const double tinyB=encoded(UINT64_C(0x0010000000000000)); //DBL_MIN, normal.
    const double tinyC=encoded(UINT64_C(0x0012000000000000)); //1.125*DBL_MIN, normal.
    const auto tinyFit=observed(tinyA,tinyB,tinyC);std::putchar(',');emit("all_normal_negative_subnormal_fit",tinyFit);
    check(tinyFit.usable&&!tinyFit.refined()&&bits(tinyFit.value)==bits(tinyB)&&tinyFit.status==ParabolicMinimumStatus::rawNegativeValue);
    check(controls(native())==controls(requested));
    const auto rawBits=bits(rawQuadratic(tinyA,tinyB,tinyC));
    std::printf("],\"normal_triplet_raw_fit_bits_hex\":\"%016llx\",\"normal_triplet_raw_fit_sign_negative\":%s}",
        static_cast<unsigned long long>(rawBits),(rawBits>>63)?"true":"false");
}
}

int main(){
    std::fenv_t environment;std::fegetenv(&environment);const auto saved=native();
    std::printf("{\"schema\":\"dsp-lab-parabolic-minimum-denormal-contracts-v1\",\"modes\":[");
    bool first=true;
    for(int rounding:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){
        check(std::fesetround(rounding)==0);const auto selected=native();
#if defined(__aarch64__)
        for(int fz=0;fz<2;++fz){if(!first)std::putchar(',');first=false;run(fz,0,(selected&~(UINT64_C(1)<<24))|(std::uint64_t(fz)<<24));}
#elif defined(__SSE__)
        for(int fz=0;fz<2;++fz)for(int daz=0;daz<2;++daz){if(!first)std::putchar(',');first=false;run(fz,daz,(selected&~((UINT64_C(1)<<15)|(UINT64_C(1)<<6)))|(std::uint64_t(fz)<<15)|(std::uint64_t(daz)<<6));}
#else
        if(!first)std::putchar(',');first=false;run(0,0,selected);
#endif
    }
    select(saved);std::fesetenv(&environment);const bool restored=native()==saved;check(restored);
    std::printf("],\"scopes\":%u,\"checks\":%u,\"failures\":%u,\"controls_restored\":%s,\"passed\":%s}\n",scopes,checks,failures,restored?"true":"false",failures?"false":"true");
    return failures?1:0;
}
