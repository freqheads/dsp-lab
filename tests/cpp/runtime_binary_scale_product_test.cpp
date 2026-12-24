#include <dsp_lab/runtime_binary_scale_product.hpp>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>

#if defined(__GNUC__) || defined(__clang__)
#define TEST_NOINLINE __attribute__((noinline))
#else
#define TEST_NOINLINE
#endif
static bool prohibitAllocation=false;
static std::size_t allocations=0,checks=0,comparisons=0,normalComparisons=0,fallbackComparisons=0;
TEST_NOINLINE void* operator new(std::size_t n){if(prohibitAllocation)++allocations;if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
TEST_NOINLINE void* operator new[](std::size_t n){if(prohibitAllocation)++allocations;if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
TEST_NOINLINE void operator delete(void*p)noexcept{std::free(p);}
TEST_NOINLINE void operator delete[](void*p)noexcept{std::free(p);}
TEST_NOINLINE void operator delete(void*p,std::size_t)noexcept{std::free(p);}
TEST_NOINLINE void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
static void require(bool good,const char* name){++checks;if(!good){std::fprintf(stderr,"FAIL %s checks=%zu comparisons=%zu\n",name,checks,comparisons);std::exit(2);}}
template<class T>using UInt=std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
template<class T>static UInt<T> bits(T x){UInt<T>r;std::memcpy(&r,&x,sizeof(x));return r;}
template<class T>static T fromBits(UInt<T>x){T r;std::memcpy(&r,&x,sizeof(r));return r;}
template<class T>struct Inputs{static inline volatile T period=T(1),start=T(0);static inline volatile std::size_t index=0,n=4;};
template<class T>struct Pair{T product,coordinate;};
template<class T>TEST_NOINLINE static Pair<T> literal(){
 const T p=Inputs<T>::period,s=Inputs<T>::start;const auto i=Inputs<T>::index,n=Inputs<T>::n;
 const T product=p*T(i)/T(n);return {product,s+product};
}
template<class T>TEST_NOINLINE static Pair<T> prepared(const dsp_lab::runtime::PreparedBinaryScaleProduct<T>& plan){
 const auto i=Inputs<T>::index;const T s=Inputs<T>::start;T product=T(-123);
 require(plan.tryProduct(i,product),"normal query accepted");return {product,s+product};
}
template<class T>TEST_NOINLINE static Pair<T> withFallback(){
 const T p=Inputs<T>::period,s=Inputs<T>::start;const auto i=Inputs<T>::index,n=Inputs<T>::n;
 dsp_lab::runtime::PreparedBinaryScaleProduct<T> plan;T product;
 if(plan.prepare(p,n)&&plan.tryProduct(i,product))return {product,s+product};
 // Keep exactly the old arithmetic outside the proven domain.
 product=p*T(i)/T(n);return {product,s+product};
}
static std::uint64_t readFPCR(){
#if defined(__aarch64__)
 std::uint64_t x;asm volatile("mrs %0, fpcr":"=r"(x));return x;
#else
 return 0;
#endif
}
static void writeFPCR(std::uint64_t x){
#if defined(__aarch64__)
 asm volatile("msr fpcr, %0\n\tisb"::"r"(x):"memory");
#else
 (void)x;
#endif
}
static std::uint64_t readFPSR(){
#if defined(__aarch64__)
 std::uint64_t x;asm volatile("mrs %0, fpsr":"=r"(x));return x;
#else
 return std::uint64_t(std::fetestexcept(FE_ALL_EXCEPT));
#endif
}
static void clearFlags(){std::feclearexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
 asm volatile("msr fpsr, xzr":::"memory");
#endif
}
template<class T>struct Observation{Pair<T>value;int error,flags;std::uint64_t fpsr;};
template<class T,class F>static Observation<T> observe(F&&fn){
 clearFlags();errno=EDOM;const auto value=fn();const int error=errno;const auto fpsr=readFPSR();const auto flags=std::fetestexcept(FE_ALL_EXCEPT);return {value,error,flags,fpsr};
}
template<class T>static void equal(const Observation<T>&a,const Observation<T>&b,const char*name){
 ++comparisons;
 if(bits(a.value.product)!=bits(b.value.product)||bits(a.value.coordinate)!=bits(b.value.coordinate)||a.error!=b.error||a.flags!=b.flags||a.fpsr!=b.fpsr){
  std::fprintf(stderr,"DIFF %s p=%llx/%llx c=%llx/%llx errno=%d/%d flags=%d/%d fpsr=%llx/%llx\n",name,
   static_cast<unsigned long long>(bits(a.value.product)),static_cast<unsigned long long>(bits(b.value.product)),
   static_cast<unsigned long long>(bits(a.value.coordinate)),static_cast<unsigned long long>(bits(b.value.coordinate)),a.error,b.error,a.flags,b.flags,
   static_cast<unsigned long long>(a.fpsr),static_cast<unsigned long long>(b.fpsr));require(false,name);
 }
 ++checks;
}
static std::uint64_t rng=0x89b1a2c3d4e5f607ULL;
static std::uint64_t randomBits(){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return rng;}
template<class T>static T valueWithExponent(int exponent,std::uint64_t fraction){
 constexpr int f=std::numeric_limits<T>::digits-1;
 const UInt<T>mask=(UInt<T>(1)<<f)-1;
 const UInt<T>encoded=UInt<T>(exponent+std::numeric_limits<T>::max_exponent-1);
 return fromBits<T>((encoded<<f)|(UInt<T>(fraction)&mask));
}
template<class T>static void query(dsp_lab::runtime::PreparedBinaryScaleProduct<T>&plan,T p,std::size_t n,std::size_t i,T start){
 Inputs<T>::period=p;Inputs<T>::n=n;Inputs<T>::index=i;Inputs<T>::start=start;
 const auto a=observe<T>([]{return literal<T>();});const auto b=observe<T>([&]{return prepared<T>(plan);});equal(a,b,"normal rounded product + separate offset/FENV");++normalComparisons;
}
template<class T>static void normalSuite(){
 using Plan=dsp_lab::runtime::PreparedBinaryScaleProduct<T>;
 const std::array<T,5>periods{T(8),T(55.125),T(400.90909090909093),T(678.46153846153845),T(1.0000000000000002)};
 for(auto n:{2ul,4ul,64ul,128ul,512ul,1024ul,2048ul,8192ul})for(T p:periods){
  Plan plan;clearFlags();errno=ERANGE;require(plan.prepare(p,n),"prepare normal");require(readFPSR()==0&&std::fetestexcept(FE_ALL_EXCEPT)==0&&errno==ERANGE,"prepare exact no extra FP flags/errno");
  for(std::size_t i=0;i<n;++i){
   T start=T(1048576.125);
   if((i&7)==1)start=T(-1048576.125);
   else if((i&7)==2)start=T(0);
   else if((i&7)==3)start=-T(0);
   else if((i&7)==4){Inputs<T>::period=p;Inputs<T>::n=n;Inputs<T>::index=i;Inputs<T>::start=T(0);start=-literal<T>().product;}
   query(plan,p,n,i,start);
  }
 }
 constexpr int digits=std::numeric_limits<T>::digits;
 for(int j=0;j<1500;++j){
  const int maxPower=std::min(digits,int(std::numeric_limits<std::size_t>::digits)-1);
  const int k=1+int(randomBits()%unsigned(maxPower));const auto n=std::size_t(1)<<k;
  const int low=std::numeric_limits<T>::min_exponent-1+k,high=std::numeric_limits<T>::max_exponent-2-k;
  const int e=low+int(randomBits()%unsigned(high-low+1));const T p=valueWithExponent<T>(e,randomBits());Plan plan;
  require(plan.prepare(p,n),"prepare randomized normal");
  for(auto i:{std::size_t(0),std::size_t(1),n/2,n-1,std::size_t(randomBits()&(n-1))}){
   Inputs<T>::period=p;Inputs<T>::n=n;Inputs<T>::index=i;Inputs<T>::start=T(0);const auto product=literal<T>().product;
   query(plan,p,n,i,-product);
  }
 }
}
template<class T>static void invalidAndFallback(){
 using Plan=dsp_lab::runtime::PreparedBinaryScaleProduct<T>;
 constexpr int f=std::numeric_limits<T>::digits-1;
 constexpr int eb=int(sizeof(T)*CHAR_BIT)-std::numeric_limits<T>::digits;
 const UInt<T>expAll=((UInt<T>(1)<<eb)-1)<<f;
 const std::array<T,10>periods{T(0),-T(0),T(-1),std::numeric_limits<T>::denorm_min(),std::numeric_limits<T>::min(),std::numeric_limits<T>::max(),fromBits<T>(expAll),fromBits<T>(expAll|(UInt<T>(1)<<(f-1))|23),fromBits<T>(expAll|31),T(1)};
 for(T p:periods)for(auto n:{0ul,1ul,3ul,4ul,8192ul})for(auto i:{0ul,1ul,3ul,8193ul}){
  Inputs<T>::period=p;Inputs<T>::n=n;Inputs<T>::index=i;Inputs<T>::start=T(.125);
  const auto a=observe<T>([]{return literal<T>();});const auto b=observe<T>([]{return withFallback<T>();});equal(a,b,"complete literal fallback bits/FENV");++fallbackComparisons;
 }
 Plan plan;require(plan.prepare(T(12.5),64),"transaction prepare");const auto oldFactor=bits(plan.factor());const auto oldDivisor=plan.divisor();
 for(T p:periods){
  clearFlags();errno=ERANGE;const bool accepted=plan.prepare(p,3);require(!accepted,"invalid divisor prepare rejected");
  require(bits(plan.factor())==oldFactor&&plan.divisor()==oldDivisor&&plan.prepared(),"invalid prepare strong preservation");require(readFPSR()==0&&errno==ERANGE,"rejection no floating effect");
 }
 T out=fromBits<T>(expAll|(UInt<T>(1)<<(f-1))|53);const auto oldOut=bits(out);require(!plan.tryProduct(64,out)&&bits(out)==oldOut,"bad index output transaction");plan.reset();require(!plan.prepared()&&!plan.tryProduct(0,out)&&bits(out)==oldOut,"reset output transaction");
 // Exact lower/upper exponent guard edges, both mantissa endpoints.
 for(int k:{1,2,6,13})for(int edge:{-1,0,1})for(auto fraction:{std::uint64_t(0),std::numeric_limits<std::uint64_t>::max()}){
  auto n=std::size_t(1)<<k;const int low=std::numeric_limits<T>::min_exponent-1+k,high=std::numeric_limits<T>::max_exponent-2-k;
  for(int e:{low+edge,high+edge}){T p=valueWithExponent<T>(e,fraction);Plan next;const bool expected=e>=low&&e<=high;require(next.prepare(p,n)==expected,"conservative exponent guards");}
 }
}
int main(){
 const auto savedFPCR=readFPCR();const auto savedRound=std::fegetround();prohibitAllocation=true;
 for(int rounding:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO})for(int flush:{0,1}){
  require(std::fesetround(rounding)==0,"set rounding");auto control=readFPCR();control=flush?(control|(std::uint64_t(1)<<24)):(control&~(std::uint64_t(1)<<24));writeFPCR(control);
  normalSuite<double>();normalSuite<float>();invalidAndFallback<double>();invalidAndFallback<float>();
 }
 require(std::fesetround(FE_TONEAREST)==0,"calibration rounding");writeFPCR(readFPCR()&~(std::uint64_t(1)<<24));
 const double p=fromBits<double>(0x3ff0000000000001ULL);Inputs<double>::period=p;Inputs<double>::n=4;Inputs<double>::index=3;Inputs<double>::start=0.;
 const double oldProduct=literal<double>().product;const double fused=std::fma(p/4.,3.,-oldProduct);require(bits(fused)!=bits(0.),"negative control catches fused offset");
 dsp_lab::runtime::PreparedBinaryScaleProduct<double> plan;require(plan.prepare(p,4),"calibration prepare");query(plan,p,4,3,-oldProduct);
 prohibitAllocation=false;require(allocations==0,"no processing C++ allocations");writeFPCR(savedFPCR);require(std::fesetround(savedRound)==0,"restore rounding");
 std::printf("{\"pass\":true,\"checks\":%zu,\"comparisons\":%zu,\"normal_comparisons\":%zu,\"fallback_comparisons\":%zu,\"processing_cpp_allocations\":%zu,\"rounding_modes\":4,\"requested_FZ_modes\":2,\"ARM_raw_FPSR\":%s}\n",checks,comparisons,normalComparisons,fallbackComparisons,allocations,
#if defined(__aarch64__)
 "true"
#else
 "false"
#endif
 );
}
