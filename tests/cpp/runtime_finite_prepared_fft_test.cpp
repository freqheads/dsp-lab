// SPDX-License-Identifier: MIT
// Strict sample-bit witnesses plus independent DFT checks. No consumer/CPU claim.
#include <dsp_lab/runtime_finite_prepared_fft.hpp>
#include <dsp_lab/runtime_paired_real_fft.hpp>
#include <algorithm>
#include <array>
#include <cfenv>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
#if defined(__GNUC__) || defined(__clang__)
#define FINITE_FFT_NOINLINE __attribute__((noinline))
#else
#define FINITE_FFT_NOINLINE
#endif

namespace {
bool trackAllocations=false;
std::uint64_t allocations=0,frees=0,checks=0,failures=0,comparisons=0,differentComponents=0;
std::size_t printedDifferences=0;
void check(bool ok,const char* message) {
    ++checks;
    if (!ok) { ++failures; if (failures<=12) std::fprintf(stderr,"FAIL: %s\n",message); }
}
template<class T> using UInt=std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
template<class T> UInt<T> bits(T value) { UInt<T> result;std::memcpy(&result,&value,sizeof(value));return result; }
template<class T> T scalar(UInt<T> value) { T result;std::memcpy(&result,&value,sizeof(result));return result; }
template<class T,std::size_t N> bool same(const std::array<std::complex<T>,N>& a,
                                         const std::array<std::complex<T>,N>& b) {
    for(std::size_t i=0;i<N;++i)
        if(bits(a[i].real())!=bits(b[i].real())||bits(a[i].imag())!=bits(b[i].imag()))return false;
    return true;
}
struct Environment {
    std::fenv_t saved{};
#if defined(__aarch64__)
    std::uint64_t fpcr=0,fpsr=0,nearest=0;
#elif defined(__SSE__)
    unsigned csr=0,nearest=0;
#endif
    Environment() {
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr":"=r"(fpcr));
        __asm__ volatile("mrs %0,fpsr":"=r"(fpsr));
#elif defined(__SSE__)
        csr=_mm_getcsr();
#endif
        check(std::feholdexcept(&saved)==0,"save/mask floating-point environment");
        check(std::fesetround(FE_TONEAREST)==0,"select RNE");
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr":"=r"(nearest));
#elif defined(__SSE__)
        nearest=_mm_getcsr();
#endif
    }
    void select(int fz) {
#if defined(__aarch64__)
        const auto value=(nearest&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(value):"memory");
        std::uint64_t actual;__asm__ volatile("mrs %0,fpcr":"=r"(actual));
        check(actual==value,"actual ARM FZ scope");
#elif defined(__SSE__)
        // FTZ changes output underflow. DAZ stays off in both x86 scopes.
        const auto value=(nearest&~((1u<<15)|(1u<<6)))|(unsigned(fz)<<15);
        _mm_setcsr(value);check(_mm_getcsr()==value,"actual SSE FTZ/DAZ scope");
#else
        (void)fz;
#endif
        check(std::fegetround()==FE_TONEAREST,"RNE active");
    }
    ~Environment() {
        std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(fpcr):"memory");
        __asm__ volatile("msr fpsr,%0"::"r"(fpsr):"memory");
#elif defined(__SSE__)
        _mm_setcsr(csr);
#endif
    }
};
template<class T,std::size_t N> void fixture(std::array<std::complex<T>,N>& a,int kind) {
    std::uint32_t state=0x517cc1b7u;
    for(std::size_t i=0;i<N;++i) {
        if(kind==0)a[i]=i==0?std::complex<T>(T(.5),T(-.25)):std::complex<T>{};
        else if(kind==1) {
            state=state*1664525u+1013904223u;const T r=T(int(state>>24)-128)/T(256);
            state=state*1664525u+1013904223u;const T q=T(int(state>>24)-128)/T(256);
            a[i]={r,q};
        } else if(kind==2) {
            const auto sign=UInt<T>(1)<<(sizeof(T)*8-1);
            a[i]={scalar<T>(i&1?sign:0),scalar<T>(i&2?sign:0)};
        } else if(kind==3) {
            const T scale=std::ldexp(T(1),sizeof(T)==4?-60:-500);
            a[i]={T(int(i%4)*2-3)*scale,T(int((i+1)%4)*2-3)*scale};
        } else {
            const auto sign=UInt<T>(1)<<(sizeof(T)*8-1);
            a[i]={scalar<T>(UInt<T>(1+i%7)|(i&1?sign:0)),
                  scalar<T>(UInt<T>(1+(i+2)%7)|(i&2?sign:0))};
        }
    }
}
template<class T,std::size_t Capacity>
FINITE_FFT_NOINLINE bool ordinary(const dsp_lab::runtime::PreparedRadix2FFT<Capacity,T>& p,
                                 std::complex<T>* values,std::size_t count,std::size_t n,bool inverse) {
    return p.runPrefix(values,count,n,inverse);
}
template<class T,std::size_t Capacity>
FINITE_FFT_NOINLINE bool finite(const dsp_lab::runtime::PreparedRadix2FFT<Capacity,T>& p,
                               std::complex<T>* values,std::size_t count,std::size_t n,bool inverse) {
    return p.tryRunFinitePrefix(values,count,n,inverse);
}
template<class T,std::size_t N> std::complex<long double> dft(
        const std::array<std::complex<T>,N>& input,std::size_t k,bool inverse) {
    constexpr long double pi=3.141592653589793238462643383279502884L;
    long double r=0,q=0,rc=0,qc=0;
    for(std::size_t i=0;i<N;++i) {
        const long double angle=(inverse?2:-2)*pi*((i*k)%N)/N;
        const auto c=std::cos(angle),s=std::sin(angle);
        const auto ar=static_cast<long double>(input[i].real()),ai=static_cast<long double>(input[i].imag());
        const auto tr=(ar*c-ai*s)-rc,nr=r+tr;rc=(nr-r)-tr;r=nr;
        const auto tq=(ar*s+ai*c)-qc,nq=q+tq;qc=(nq-q)-tq;q=nq;
    }
    return inverse?std::complex<long double>(r/N,q/N):std::complex<long double>(r,q);
}
template<class T,std::size_t N> void transforms(int fz) {
    constexpr std::size_t capacity=N>2048?N:2048;
    using Plan=dsp_lab::runtime::PreparedRadix2FFT<capacity,T>;
    Plan plan;check(plan.prepare(capacity),"prepare maximum once");
    for(int kind=0;kind<5;++kind)for(bool inverse:{false,true}) {
        std::array<std::complex<T>,N> input{};fixture(input,kind);
        std::array<std::complex<T>,capacity> expected{},observed{};
        const std::complex<T> sentinel(T(173.25),T(-91.5));
        expected.fill(sentinel);observed.fill(sentinel);
        for(std::size_t i=0;i<N;++i)expected[i]=observed[i]=input[i];
        check(ordinary(plan,expected.data(),capacity,N,inverse),"ordinary reference accepts");
        check(finite(plan,observed.data(),capacity,N,inverse),"checked finite domain accepts");
        std::size_t differences=0;
        for(std::size_t i=0;i<N;++i)for(int component=0;component<2;++component) {
            const T a=component?expected[i].imag():expected[i].real();
            const T b=component?observed[i].imag():observed[i].real();
            if(bits(a)!=bits(b)) {
                ++differences;++differentComponents;
                if(printedDifferences++<16)std::printf("difference bits=%zu n=%zu fixture=%d inverse=%d fz=%d bin=%zu component=%d old=%llx finite=%llx\n",
                    sizeof(T)*8,N,kind,int(inverse),fz,i,component,
                    static_cast<unsigned long long>(bits(a)),static_cast<unsigned long long>(bits(b)));
            }
        }
        ++comparisons;check(differences==0,"strict ordinary/finite complete-prefix sample bits");
        for(std::size_t i=N;i<capacity;++i)
            check(bits(observed[i].real())==bits(sentinel.real())&&bits(observed[i].imag())==bits(sentinel.imag()),"suffix sentinel unchanged");
        long double l1=0;
        for(const auto& v:input)l1+=std::abs(static_cast<long double>(v.real()))+std::abs(static_cast<long double>(v.imag()));
        // The existing prepared-plan oracle bound, declared before execution.
        const long double bound=32*std::numeric_limits<T>::epsilon()*std::log2(static_cast<long double>(N))*std::max(1.L,l1)/(inverse?N:1);
        for(std::size_t k:{std::size_t(0),N/2,std::size_t(7%N)}) {
            const auto ref=dft(input,k,inverse);
            check(std::abs(static_cast<long double>(observed[k].real())-ref.real())<=bound&&
                  std::abs(static_cast<long double>(observed[k].imag())-ref.imag())<=bound,"independent compensated DFT bins");
        }
        std::printf("case bits=%zu n=%zu fixture=%d inverse=%d fz=%d different_components=%zu\n",sizeof(T)*8,N,kind,int(inverse),fz,differences);
    }
}
template<class T> void guardsAndFallback() {
    using Plain=dsp_lab::runtime::PreparedRadix2FFT<8,T>;
    using Optional=dsp_lab::runtime::FinitePreparedRadix2FFT<8,T>;
    std::array<std::complex<T>,8> a{};fixture(a,1);const auto original=a;
    Plain plain;Optional selected;
    check(!plain.tryRunFinitePrefix(a.data(),a.size(),8)&&same(a,original),"unprepared finite decline transaction");
    check(plain.prepare(8)&&selected.prepare(8),"prepare guarded plans");
    for(std::size_t n:{std::size_t(0),std::size_t(1),std::size_t(3),std::size_t(16)})
        check(!plain.tryRunFinitePrefix(a.data(),a.size(),n)&&same(a,original),"invalid prefix no writes");
    check(!plain.tryRunFinitePrefix(nullptr,8,8)&&same(a,original),"null no writes");
    check(!plain.tryRunFinitePrefix(a.data(),7,8)&&same(a,original),"short extent no writes");
    const T limit=((std::numeric_limits<T>::max()/T(64))/T(8))/T(8);
    const auto sign=UInt<T>(1)<<(sizeof(T)*8-1);
    const auto exponent=sizeof(T)==4?UInt<T>(0x7f800000u):UInt<T>(0x7ff0000000000000ull);
    const std::array<T,7> outside{std::nextafter(limit,std::numeric_limits<T>::infinity()),
        std::numeric_limits<T>::max(),std::numeric_limits<T>::infinity(),-std::numeric_limits<T>::infinity(),
        std::numeric_limits<T>::quiet_NaN(),scalar<T>(exponent|UInt<T>(1)),scalar<T>(sign|exponent|UInt<T>(1))};
    for(T value:outside)for(int component=0;component<2;++component) {
        fixture(a,1);a[7]=component?std::complex<T>(T(.25),value):std::complex<T>(value,T(-.25));
        const auto before=a;
        check(!plain.tryRunFinitePrefix(a.data(),a.size(),8)&&same(a,before),"nonfinite/out-of-bound late component rejects before any write");
        auto reference=before;
        check(ordinary(plain,reference.data(),reference.size(),8,false),"literal fallback reference accepts sample content");
        selected.resetStatistics();
        check(selected.forward(a),"wrapper ordinary fallback accepts content");
        check(same(a,reference),"strict literal original fallback sample bits including exceptional content");
        const auto counts=selected.statistics();
        check(counts.finiteRuns==0&&counts.fallbackRuns==1&&counts.rejectedCalls==0,"truthful completed fallback counts");
    }
    a.fill({limit,-limit});check(plain.tryRunFinitePrefix(a.data(),a.size(),8),"inclusive finite component bound");
    for(const auto& v:a)check(std::isfinite(v.real())&&std::isfinite(v.imag()),"boundary transform intermediates/output finite");
    fixture(a,1);selected.resetStatistics();check(selected.forward(a),"wrapper finite selection");
    auto c=selected.statistics();check(c.finiteRuns==1&&c.fallbackRuns==0&&c.rejectedCalls==0,"truthful finite count");
    check(!selected.prepare(3)&&selected.size()==8&&selected.statistics().finiteRuns==1,"failed prepare preserves prior plan/counters");
    const auto saved=a;check(!selected.runPrefix(a.data(),a.size(),3)&&same(a,saved),"invalid wrapper rejects without sample writes");
    check(selected.statistics().rejectedCalls==1,"invalid fallback counted as rejection");
    selected.reset();check(!selected.prepared()&&selected.size()==0&&selected.statistics().finiteRuns==0,"reset invalidates and clears counts");
    check(selected.prepare(2)&&selected.size()==2,"reprepare smaller prefix");
}
template<class T> void paired() {
    using Default=dsp_lab::runtime::PairedRealFFT<8,T>;
    using Plan=dsp_lab::runtime::FinitePreparedRadix2FFT<8,T>;
    using Pair=dsp_lab::runtime::PairedRealFFT<8,T,Plan>;
    static_assert(std::is_same<typename Default::Plan,dsp_lab::runtime::PreparedRadix2FFT<8,T>>::value,"old paired default remains the original plan");
    Plan plan;check(plan.prepare(8),"optional paired plan prepares");
    std::array<std::complex<T>,8> left{},right{},outL{},outR{},work{};
    for(std::size_t i=0;i<8;++i){left[i]={T(int(i)-4)/T(8),0};right[i]={-left[i].real()/T(2),0};}
    check(Pair::forward(plan,left.data(),right.data(),8,outL.data(),outR.data(),work.data(),8,8,T(4)),"trailing PlanType accepts optional wrapper");
    check(plan.statistics().finiteRuns==1,"paired route uses checked optional plan");
}
} // namespace

void* operator new(std::size_t n) { if(trackAllocations)++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc(); }
void operator delete(void* p) noexcept { if(trackAllocations&&p)++frees;std::free(p); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p,std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p,std::size_t) noexcept { ::operator delete(p); }

int main() {
    const auto originalRound=std::fegetround();
#if defined(__aarch64__)
    std::uint64_t originalFpcr,originalFpsr;__asm__ volatile("mrs %0,fpcr":"=r"(originalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(originalFpsr));
#elif defined(__SSE__)
    const auto originalCsr=_mm_getcsr();
#endif
#if defined(__aarch64__) || defined(__SSE__)
    constexpr int scopes=2;
#else
    constexpr int scopes=1;
#endif
    { Environment env;
      for(int fz=0;fz<scopes;++fz) {
        env.select(fz);trackAllocations=true;
        transforms<float,2>(fz);transforms<float,8>(fz);transforms<float,2048>(fz);transforms<float,8192>(fz);
        transforms<double,2>(fz);transforms<double,8>(fz);transforms<double,2048>(fz);transforms<double,8192>(fz);
        guardsAndFallback<float>();guardsAndFallback<double>();paired<float>();paired<double>();
        trackAllocations=false;check(std::fegetround()==FE_TONEAREST,"operations keep caller rounding");
      }
    }
    check(std::fegetround()==originalRound,"restore caller rounding");
#if defined(__aarch64__)
    std::uint64_t finalFpcr,finalFpsr;__asm__ volatile("mrs %0,fpcr":"=r"(finalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(finalFpsr));
    check(finalFpcr==originalFpcr&&finalFpsr==originalFpsr,"restore caller FPCR/FPSR");
#elif defined(__SSE__)
    check(_mm_getcsr()==originalCsr,"restore caller MXCSR");
#endif
    check(allocations==0&&frees==0,"setup/reset/finite/fallback/paired paths allocate and free no C++ objects");
    const auto processingAllocations=allocations,processingFrees=frees;
    trackAllocations=true;void* witness=::operator new(32);::operator delete(witness);trackAllocations=false;
    check(allocations==1&&frees==1,"allocation-hook positive control");
    std::printf("finite_fft checks=%llu failures=%llu exact_cases=%llu different_components=%llu fz_scopes=%d processing_allocations=%llu processing_frees=%llu\n",
        static_cast<unsigned long long>(checks),static_cast<unsigned long long>(failures),static_cast<unsigned long long>(comparisons),
        static_cast<unsigned long long>(differentComponents),scopes,static_cast<unsigned long long>(processingAllocations),static_cast<unsigned long long>(processingFrees));
    return failures?1:0;
}
