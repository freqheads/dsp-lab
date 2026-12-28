// SPDX-License-Identifier: MIT
// Frozen dev21 default and independent exact-RNE factor contracts.
#include <algorithm>
#include <array>
#include <cmath>
#include <cfenv>
#include <cstddef>
#include <cstring>
#include <limits>
#include <type_traits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#include <dsp_lab/runtime_spline.hpp>
#include "runtime_spline_dev21.hpp"
#undef private
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include "runtime_spline_compact_expected.hpp"

static std::size_t allocations = 0;
void* operator new(std::size_t n) { ++allocations; if (auto* p=std::malloc(n)) return p; throw std::bad_alloc(); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
static void fail(const char* what, std::size_t i=0, std::size_t j=0) {
    std::fprintf(stderr,"DEFECT %s i=%zu j=%zu\n",what,i,j); std::exit(1);
}
static void require(bool x, const char* what, std::size_t i=0, std::size_t j=0) { if (!x) fail(what,i,j); }
template<class T> static auto bits(T x) {
    using U = std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
    U u; std::memcpy(&u,&x,sizeof u); return u;
}
template<class T> static void exact(T a,T b,const char* what,std::size_t i=0,std::size_t j=0) {
    if (bits(a)!=bits(b)) {
        std::fprintf(stderr,"bits actual=%llx expected=%llx\n",(unsigned long long)bits(a),(unsigned long long)bits(b));
        fail(what,i,j);
    }
}
template<class T> using S=dsp_lab::runtime::UniformNaturalCubicSpline<4095,T>;
template<class T> using O=dsp_lab::original_runtime::UniformNaturalCubicSpline<4095,T>;
template<class T,std::size_t P=16> using B=dsp_lab::runtime::UniformNaturalCubicSplineCompactRneFactors<P,T>;
template<class T> static std::uint64_t expected(unsigned i,unsigned field) {
    if constexpr(sizeof(T)==4) return expected_float[std::min(i,tail_float)-1][field];
    else return expected_double[std::min(i,tail_double)-1][field];
}

template<class T> static void factors() {
    const B<T> bank(typename B<T>::RoundToNearestLifetime{});
    require(bank.ready(),"owner ready");
    require(bank.tailIndex()==(sizeof(T)==4?tail_float:tail_double),"native vs integer tail");
    const B<T,2> small(typename B<T,2>::RoundToNearestLifetime{});
    require(!small.ready(),"undersized owner");
    T od=T(19),os=T(20),orr=T(21);
    require(!small.factor(1,od,os,orr),"undersized read");
    exact(od,T(19),"failed owner read output");
    require(!bank.factor(0,od,os,orr),"zero index read");
    exact(od,T(19),"zero owner read output");
    for(unsigned count=2;count<=4095;++count) {
        T prev=0;
        for(unsigned i=1;i+1<count;++i) {
            const T d=T(4)-prev, six=T(6)/d, r=T(1)/d;
            T bd=0,bs=0,br=0;
            require(bank.factor(i,bd,bs,br),"factor read",count,i);
            exact(bd,d,"native denominator",count,i);
            exact(bs,six,"native six",count,i);
            exact(br,r,"native reciprocal",count,i);
            require(bits(bd)==expected<T>(i,0),"integer denominator",count,i);
            require(bits(bs)==expected<T>(i,1),"integer six",count,i);
            require(bits(br)==expected<T>(i,2),"integer reciprocal",count,i);
            prev=r;
        }
    }
    T bd=0,bs=0,br=0;
    require(bank.factor(std::numeric_limits<std::size_t>::max(),bd,bs,br),"unbounded stationary tail");
    require(bits(br)==expected<T>(4093,2),"size max tail");
}

template<class T> static void compareState(const S<T>& s,const O<T>& o,unsigned count) {
    require(s.valid()==o.valid() && s.size()==o.size(),"valid size");
    exact(s.origin(),o.origin(),"origin"); exact(s.spacing(),o.spacing(),"spacing"); exact(s.end(),o.end(),"end");
    for(unsigned i=0;i<count;++i) {
        exact(s.values_[i],o.values_[i],"private values",count,i);
        exact(s.second_[i],o.second_[i],"private seconds",count,i);
        if(i+1<count) exact(s.reciprocal_[i],o.reciprocal_[i],"private reciprocal",count,i);
    }
}

template<class T> static void splines() {
    static_assert(sizeof(S<T>)==sizeof(O<T>));
    static_assert(alignof(S<T>)==alignof(O<T>));
    const B<T> bank(typename B<T>::RoundToNearestLifetime{});
    S<T> s, ordinary; O<T> o;
    std::array<T,4095> values{};
    constexpr unsigned counts[]={4095,2,3,4,8,9,13,15,16,17,31,32,33,127,128,511,1024};
    for(unsigned pattern=0;pattern<6;++pattern) {
        std::uint32_t rng=0x87394211;
        for(unsigned i=0;i<values.size();++i) {
            rng=rng*1664525u+1013904223u;
            const T v=T(int(rng>>16)-32768)/T(65536);
            if(pattern==0) values[i]=T(1);
            if(pattern==1) values[i]=v;
            if(pattern==2) values[i]=v*std::numeric_limits<T>::min();
            if(pattern==3) values[i]=i&1 ? T(-0.0) : T(0.0);
            if(pattern==4) values[i]=i&1 ? T(0.875) : T(-0.875);
            if(pattern==5) values[i]=v*T(1e-18);
        }
        for(unsigned count:counts) {
            const T origin=T(-2),spacing=T(.125);
            const bool a=s.prepareWithCompactRneFactors(bank,values.data(),count,origin,spacing);
            const bool b=o.prepare(values.data(),count,origin,spacing);
            require(a==b && a,"prepare",count,pattern);
            compareState(s,o,count);
            require(ordinary.prepare(values.data(),count,origin,spacing),"default prepare");
            compareState(ordinary,o,count);
            for(unsigned order=0;order<=2;++order) for(unsigned k=0;k<65;++k) {
                const T x=origin+T(count-1)*spacing*T(k)/T(64);
                T actual=T(19),expected=T(19);
                const bool ar=s.evaluate(x,actual,order),er=o.evaluate(x,expected,order);
                require(ar==er,"evaluation status",count,k); exact(actual,expected,"evaluation",count,k);
            }
        }
    }
    // Owner destruction after successful preparation cannot affect the spline.
    { const B<T> local(typename B<T>::RoundToNearestLifetime{});
      require(s.prepareWithCompactRneFactors(local,values.data(),17),"owner lifetime prepare"); }
    T output=19;
    require(s.evaluate(T(3.5),output),"owner lifetime evaluate");
    const B<T,2> small(typename B<T,2>::RoundToNearestLifetime{});
    require(!s.prepareWithCompactRneFactors(small,values.data(),17),"small owner invalidates");
    require(!s.valid() && s.size()==0,"small owner reset");
    for(unsigned which=0;which<12;++which) {
        const T* ptr=values.data(); std::size_t count=17; T origin=0,spacing=1;
        if(which==0) ptr=nullptr;
        if(which==1) count=0;
        if(which==2) count=1;
        if(which==3) count=4096;
        if(which==4) origin=std::numeric_limits<T>::infinity();
        if(which==5) spacing=std::numeric_limits<T>::quiet_NaN();
        if(which==6) spacing=0;
        if(which==7) spacing=-1;
        if(which==8) spacing=std::numeric_limits<T>::max();
        if(which==9) {origin=std::numeric_limits<T>::max(); spacing=1;}
        T saved=values[3];
        if(which==10) values[3]=std::numeric_limits<T>::quiet_NaN();
        if(which==11) {values[3]=std::numeric_limits<T>::max();}
        require(!s.prepareWithCompactRneFactors(bank,ptr,count,origin,spacing),"invalid input",which);
        require(!s.valid() && s.size()==0,"invalid reset",which);
        output=19; require(!s.evaluate(0,output),"invalid evaluation",which); exact(output,T(19),"failed output",which);
        values[3]=saved;
    }
    s.reset(); require(!s.valid() && s.size()==0,"reset");
}

template<class T> static void unsupportedRounding() {
    for(int mode:{FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}) {
        require(std::fesetround(mode)==0,"set unsupported rounding");
        const B<T> b(typename B<T>::RoundToNearestLifetime{});
        require(!b.ready(),"unsupported rounding owner");
        S<T> s; T values[2]={0,1};
        require(!s.prepareWithCompactRneFactors(b,values,2),"unsupported owner prep");
        require(!s.valid(),"unsupported owner reset");
    }
    require(std::fesetround(FE_TONEAREST)==0,"restore nearest");
}
static void exceptionObservation() {
    std::feclearexcept(FE_ALL_EXCEPT);
    B<double> b(B<double>::RoundToNearestLifetime{});
    const int setup=std::fetestexcept(FE_ALL_EXCEPT);
    double values[17]={}; S<double> s; O<double> o;
    std::feclearexcept(FE_ALL_EXCEPT);
    require(o.prepare(values,17),"exception ordinary");
    const int ordinary=std::fetestexcept(FE_ALL_EXCEPT);
    std::feclearexcept(FE_ALL_EXCEPT);
    require(s.prepareWithCompactRneFactors(b,values,17),"exception compact");
    const int compact=std::fetestexcept(FE_ALL_EXCEPT);
    std::printf("{\"setup\":%d,\"ordinary\":%d,\"compact\":%d,\"FE_INEXACT\":%d}",setup,ordinary,compact,FE_INEXACT);
}
int main() {
    require(std::fesetround(FE_TONEAREST)==0,"nearest");
    unsupportedRounding<float>(); unsupportedRounding<double>();
    unsigned modes=1;
#if defined(__aarch64__)
    std::uint64_t originalFpcr; __asm__ __volatile__("mrs %0, fpcr":"=r"(originalFpcr));
    modes=2;
#endif
    for(unsigned mode=0;mode<modes;++mode) {
#if defined(__aarch64__)
        const std::uint64_t fpcr=(originalFpcr&~(std::uint64_t(1)<<24))|(std::uint64_t(mode)<<24);
        __asm__ __volatile__("msr fpcr, %0"::"r"(fpcr):"memory");
#endif
        factors<float>(); factors<double>(); splines<float>(); splines<double>();
    }
#if defined(__aarch64__)
    __asm__ __volatile__("msr fpcr, %0"::"r"(originalFpcr):"memory");
#endif
    require(allocations==0,"no allocations");
    std::printf("{\"status\":\"pass\",\"fz_modes\":%u,\"counts_each_type_per_fz\":4094,\"allocation_count\":%zu,\"float_owner_bytes\":%zu,\"double_owner_bytes\":%zu,\"float_spline_bytes\":%zu,\"double_spline_bytes\":%zu,\"exceptions\":",modes,allocations,sizeof(B<float>),sizeof(B<double>),sizeof(S<float>),sizeof(S<double>));
    exceptionObservation(); std::printf("}\n");
}
