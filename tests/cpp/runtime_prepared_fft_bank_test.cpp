// SPDX-License-Identifier: MIT
// Actual stored table bits and complete output bits; no locality/CPU claim.
#include <dsp_lab/runtime_prepared_fft_bank.hpp>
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
#include <initializer_list>
#include <limits>
#include <new>
#include <type_traits>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
#if defined(__GNUC__) || defined(__clang__)
#define BANK_NOINLINE __attribute__((noinline))
#else
#define BANK_NOINLINE
#endif

namespace {
bool tracking=false;
std::uint64_t allocations=0,frees=0,checks=0,failures=0,tableDifferences=0,outputDifferences=0;
std::size_t printed=0;
void check(bool ok,const char* message){++checks;if(!ok&&++failures<=12)std::fprintf(stderr,"FAIL: %s\n",message);}
template<class T>using UInt=std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
template<class T>UInt<T> bits(T value){UInt<T> result;std::memcpy(&result,&value,sizeof(value));return result;}
template<class T>T scalar(UInt<T> value){T result;std::memcpy(&result,&value,sizeof(result));return result;}
template<class T>bool sameComplex(std::complex<T> a,std::complex<T> b){return bits(a.real())==bits(b.real())&&bits(a.imag())==bits(b.imag());}
template<class T,std::size_t N>bool same(const std::array<std::complex<T>,N>& a,const std::array<std::complex<T>,N>& b){
    for(std::size_t i=0;i<N;++i) {
        if(!sameComplex(a[i],b[i]))return false;
    }
    return true;
}
struct Environment {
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
        check(std::feholdexcept(&saved)==0&&std::fesetround(FE_TONEAREST)==0,"save/mask environment and select RNE");
#if defined(__aarch64__)
        __asm__ volatile("mrs %0,fpcr":"=r"(nearest));
#elif defined(__SSE__)
        nearest=_mm_getcsr();
#endif
    }
    void select(int fz){
#if defined(__aarch64__)
        const auto value=(nearest&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(value):"memory");std::uint64_t actual;__asm__ volatile("mrs %0,fpcr":"=r"(actual));check(actual==value,"actual ARM FZ");
#elif defined(__SSE__)
        const auto value=(nearest&~((1u<<15)|(1u<<6)))|(unsigned(fz)<<15);_mm_setcsr(value);check(_mm_getcsr()==value,"actual SSE FTZ with DAZ off");
#else
        (void)fz;
#endif
        check(std::fegetround()==FE_TONEAREST,"RNE active");
    }
    ~Environment(){std::fesetenv(&saved);
#if defined(__aarch64__)
        __asm__ volatile("msr fpcr,%0\n\tisb"::"r"(fpcr):"memory");__asm__ volatile("msr fpsr,%0"::"r"(fpsr):"memory");
#elif defined(__SSE__)
        _mm_setcsr(csr);
#endif
    }
};
template<class T>using Bank=dsp_lab::runtime::PreparedRadix2FFTBank<64,8192,T>;
template<class T>using Maximum=dsp_lab::runtime::PreparedRadix2FFT<8192,T>;
template<class T>void fixture(std::array<std::complex<T>,8192>& a,std::size_t n,int kind){
    a.fill({T(173.25),T(-91.5)});std::uint32_t state=0x517cc1b7u;
    for(std::size_t i=0;i<n;++i){
        if(kind==0)a[i]=i==0?std::complex<T>(T(.5),T(-.25)):std::complex<T>{};
        else if(kind==1){state=state*1664525u+1013904223u;const T r=T(int(state>>24)-128)/T(256);state=state*1664525u+1013904223u;a[i]={r,T(int(state>>24)-128)/T(256)};}
        else if(kind==2){const auto sign=UInt<T>(1)<<(sizeof(T)*8-1);a[i]={scalar<T>(i&1?sign:0),scalar<T>(i&2?sign:0)};}
        else if(kind==3){const T scale=std::ldexp(T(1),sizeof(T)==4?-60:-500);a[i]={T(int(i%4)*2-3)*scale,T(int((i+1)%4)*2-3)*scale};}
        else{const auto sign=UInt<T>(1)<<(sizeof(T)*8-1);a[i]={scalar<T>(UInt<T>(1+i%7)|(i&1?sign:0)),scalar<T>(UInt<T>(1+(i+2)%7)|(i&2?sign:0))};}
    }
}
template<class T>BANK_NOINLINE bool maximumRun(const Maximum<T>& plan,std::complex<T>* p,std::size_t n,bool inverse){return plan.runPrefix(p,8192,n,inverse);}
template<class T>BANK_NOINLINE bool bankRun(const Bank<T>& plan,std::complex<T>* p,std::size_t n,bool inverse){return plan.runPrefix(p,8192,n,inverse);}
template<class T>void tablesAndTransforms(int fz){
    Bank<T> bank;Maximum<T> maximum;
    static_assert(Bank<T>::planCount()==8&&Bank<T>::minimumSize()==64&&Bank<T>::capacity()==8192,"explicit geometric range");
    static_assert(sizeof(Bank<T>)<2*sizeof(Maximum<T>)+sizeof(typename Bank<T>::Statistics)+256,"bank storage is geometric, not eight maximum plans");
    check(bank.prepare()&&maximum.prepare(8192)&&bank.preparedPlanCount()==8,"prepare all eight child plans outside processing");
    std::size_t sizeIndex=0;
    for(std::size_t n=64;n<=8192;n*=2,++sizeIndex){
        const auto stride=8192/n;std::size_t shift=0;for(auto length=n;length<8192;length*=2)++shift;
        for(std::size_t k=0;k<n/2;++k){
            std::complex<T> a{},b{};check(bank.readPreparedRoot(n,k,a)&&maximum.readPreparedRoot(k*stride,b),"read actual stored roots");
            if(!sameComplex(a,b)){++tableDifferences;if(printed++<16)std::printf("table_difference bits=%zu n=%zu k=%zu fz=%d bank=(%llx,%llx) max=(%llx,%llx)\n",sizeof(T)*8,n,k,fz,static_cast<unsigned long long>(bits(a.real())),static_cast<unsigned long long>(bits(a.imag())),static_cast<unsigned long long>(bits(b.real())),static_cast<unsigned long long>(bits(b.imag())));}
            check(sameComplex(a,b),"strict actual root bits, child vs maximum stride");
        }
        for(std::size_t i=0;i<n;++i){std::size_t a=0,b=0;check(bank.readPreparedReverse(n,i,a)&&maximum.readPreparedReverse(i,b)&&a==(b>>shift),"actual reversal entries equal shifted maximum prefix");}
        std::array<std::complex<T>,8192> input{},reference{},observed{};
        for(int kind=0;kind<5;++kind)for(bool inverse:{false,true}){
            fixture(input,n,kind);reference=input;observed=input;
            check(maximumRun(maximum,reference.data(),n,inverse)&&bankRun(bank,observed.data(),n,inverse),"both original combined transforms accepted");
            std::size_t changed=0;
            for(std::size_t i=0;i<n;++i)if(!sameComplex(reference[i],observed[i])){++changed;++outputDifferences;if(printed++<16)std::printf("output_difference bits=%zu n=%zu fixture=%d inverse=%d fz=%d bin=%zu bank=(%llx,%llx) max=(%llx,%llx)\n",sizeof(T)*8,n,kind,int(inverse),fz,i,static_cast<unsigned long long>(bits(observed[i].real())),static_cast<unsigned long long>(bits(observed[i].imag())),static_cast<unsigned long long>(bits(reference[i].real())),static_cast<unsigned long long>(bits(reference[i].imag())));}
            check(changed==0,"strict complete bank/maximum FFT sample bits");
            bool suffix=true;for(std::size_t i=n;i<8192;++i)suffix=suffix&&sameComplex(observed[i],input[i]);check(suffix,"every suffix sentinel preserved");
            std::printf("bank_case bits=%zu n=%zu fixture=%d inverse=%d fz=%d different_bins=%zu\n",sizeof(T)*8,n,kind,int(inverse),fz,changed);
        }
        check(bank.statistics().runsBySize[sizeIndex]==10,"real per-size completed-call counter");
    }
    const auto counts=bank.statistics();check(counts.rejectedCalls==0&&std::all_of(counts.runsBySize.begin(),counts.runsBySize.end(),[](auto n){return n==10;}),"all sizes selected, table reads did not add runs");
    std::printf("bank_storage bits=%zu bytes=%zu maximum_plan_bytes=%zu\n",sizeof(T)*8,sizeof(bank),sizeof(maximum));
}
template<class T>void guardsResetAndPair(){
    Bank<T> bank;std::array<std::complex<T>,8192> a{};fixture(a,64,1);const auto before=a;
    std::complex<T> root(T(7),T(-9));std::size_t reversal=123;
    dsp_lab::runtime::PreparedRadix2FFT<8,T> diagnosticPlan;
    check(!diagnosticPlan.readPreparedRoot(0,root)&&!diagnosticPlan.readPreparedReverse(0,reversal)&&sameComplex(root,{T(7),T(-9)})&&reversal==123,"original plan unprepared diagnostics preserve outputs");
    check(diagnosticPlan.prepare(8)&&!diagnosticPlan.readPreparedRoot(4,root)&&!diagnosticPlan.readPreparedReverse(8,reversal)&&sameComplex(root,{T(7),T(-9)})&&reversal==123,"original plan out-of-range diagnostics preserve outputs");
    check(!bank.readPreparedRoot(64,0,root)&&sameComplex(root,{T(7),T(-9)})&&!bank.readPreparedReverse(64,0,reversal)&&reversal==123,"unprepared diagnostics preserve outputs");
    check(!bank.runPrefix(a.data(),a.size(),64)&&same(a,before),"unprepared sample transaction");
    check(bank.prepare(128)&&bank.preparedPlanCount()==2&&bank.size()==128,"prepare only supported children through128");
    for(std::size_t n:{std::size_t(0),std::size_t(32),std::size_t(96),std::size_t(256),std::size_t(16384)})check(!bank.runPrefix(a.data(),a.size(),n)&&same(a,before),"invalid prefix no caller writes");
    check(!bank.runPrefix(nullptr,8192,64)&&!bank.runPrefix(a.data(),63,64)&&same(a,before),"null/short transactions");
    check(!bank.readPreparedRoot(256,0,root)&&!bank.readPreparedRoot(64,32,root)&&sameComplex(root,{T(7),T(-9)})&&!bank.readPreparedReverse(64,64,reversal)&&reversal==123,"unprepared child/index diagnostics preserve outputs");
    std::complex<T> oldRoot{},newRoot{};check(bank.readPreparedRoot(64,3,oldRoot),"capture table before invalid prepare");const auto rejected=bank.statistics().rejectedCalls;
    for(std::size_t n:{std::size_t(0),std::size_t(32),std::size_t(96),std::size_t(16384)})check(!bank.prepare(n)&&bank.size()==128&&bank.preparedPlanCount()==2&&bank.statistics().rejectedCalls==rejected,"invalid prepare preserves published state and counters");
    check(bank.readPreparedRoot(64,3,newRoot)&&sameComplex(oldRoot,newRoot),"invalid prepare retains actual table bits");
    check(bank.prepare(8192)&&bank.preparedPlanCount()==8&&bank.statistics().rejectedCalls==0,"larger reprepare clears counters");
    Maximum<T> maximum;check(maximum.prepare(8192),"ordinary exceptional-content reference");
    for(T value:{std::numeric_limits<T>::infinity(),std::numeric_limits<T>::quiet_NaN()}){
        fixture(a,64,1);a[63]={value,T(-.25)};auto reference=a;check(maximumRun(maximum,reference.data(),64,false)&&bank.forward(a,64)&&same(a,reference),"original ordinary nonfinite-content behavior, no added bank guard");
    }
    bank.resetStatistics();check(bank.statistics().runsBySize[0]==0&&bank.preparedPlanCount()==8,"counter reset retains prepared owners");
    bank.reset();check(!bank.prepared()&&bank.size()==0&&bank.preparedPlanCount()==0&&!bank.readPreparedRoot(64,0,root),"reset invalidates all children");
    check(bank.prepare(64)&&bank.preparedPlanCount()==1,"smaller reprepare");
    using Pair=dsp_lab::runtime::PairedRealFFT<8192,T,Bank<T>>;
    std::array<std::complex<T>,8192> left{},right{},outL{},outR{},work{};
    for(std::size_t i=0;i<64;++i){left[i]={T(int(i%8)-4)/T(8),0};right[i]={-left[i].real()/T(2),0};}
    check(Pair::forward(bank,left.data(),right.data(),8192,outL.data(),outR.data(),work.data(),8192,64,T(4)),"paired explicit bank PlanType accepted");
    check(bank.statistics().runsBySize[0]==1,"paired dispatch counts an actual selected child call");
}
} // namespace
void* operator new(std::size_t n){if(tracking)++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{if(tracking&&p)++frees;std::free(p);}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,std::size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::size_t)noexcept{::operator delete(p);}
int main(){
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
    {Environment env;for(int fz=0;fz<scopes;++fz){env.select(fz);tracking=true;tablesAndTransforms<float>(fz);tablesAndTransforms<double>(fz);guardsResetAndPair<float>();guardsResetAndPair<double>();tracking=false;check(std::fegetround()==FE_TONEAREST,"API keeps caller rounding");}}
    check(std::fegetround()==originalRound,"restore rounding");
#if defined(__aarch64__)
    std::uint64_t finalFpcr,finalFpsr;__asm__ volatile("mrs %0,fpcr":"=r"(finalFpcr));__asm__ volatile("mrs %0,fpsr":"=r"(finalFpsr));check(finalFpcr==originalFpcr&&finalFpsr==originalFpsr,"restore FPCR/FPSR");
#elif defined(__SSE__)
    check(_mm_getcsr()==originalCsr,"restore MXCSR");
#endif
    const auto processingAllocations=allocations,processingFrees=frees;check(allocations==0&&frees==0,"all setup/run/reset/getter/paired calls allocate and free no C++ objects");
    tracking=true;void* witness=::operator new(32);::operator delete(witness);tracking=false;check(allocations==1&&frees==1,"allocation-hook positive control");
    std::printf("bank_fft checks=%llu failures=%llu table_differences=%llu output_differences=%llu fz_scopes=%d processing_allocations=%llu processing_frees=%llu\n",static_cast<unsigned long long>(checks),static_cast<unsigned long long>(failures),static_cast<unsigned long long>(tableDifferences),static_cast<unsigned long long>(outputDifferences),scopes,static_cast<unsigned long long>(processingAllocations),static_cast<unsigned long long>(processingFrees));return failures?1:0;
}
