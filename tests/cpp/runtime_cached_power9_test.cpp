// SPDX-License-Identifier: MIT
// Optional power-cache numerical, lifecycle and allocation contracts.
// Derived from the bounded owner046 and independent owner050 checks.
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include "allocation_test_attributes.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
namespace rt=dsp_lab::runtime;
static std::size_t checks=0,comparisons=0,processingAllocations=0;
static bool forbid=false,failNext=false;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){if(forbid)++processingAllocations;if(failNext){failNext=false;throw std::bad_alloc();}if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void*p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void*p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void*p,std::size_t)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line%d %s check%zu\n",__LINE__,#x,checks);std::exit(2);}}while(0)
using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
template<class C,class=void>struct CanBorrowRvalue:std::false_type{};
template<class C>struct CanBorrowRvalue<C,std::void_t<decltype(std::declval<const C&&>().beginReadSession(std::declval<const typename C::Histories&>()))>>:std::true_type{};
using Default=rt::CachedPower9History<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma>;
static_assert(!CanBorrowRvalue<Default>::value);
static_assert(!std::is_copy_constructible_v<Default> && !std::is_move_constructible_v<Default>);
using Pair=Default::Values;
using Frame=std::array<Pair,10>;
using Window=std::array<std::array<float,2>,64>;
static Frame independentFir(const Default::Coefficients& coefficients,const Window& w){Frame f{};for(unsigned tap=0;tap<64;++tap)for(unsigned k=0;k<10;++k)for(unsigned c=0;c<2;++c)f[k][c]=std::fma(double(w[tap][c]),coefficients[tap][k],f[k][c]);return f;}
static Pair independentHorner(const Frame& f,double x){Pair p{};for(unsigned c=0;c<2;++c){double z=f[9][c];for(int k=8;k>=0;--k)z=std::fma(x,z,f[unsigned(k)][c]);p[c]=z;}return p;}
static Pair independentEstrin(const Frame& f,double x){const double x2=x*x,x4=x2*x2,x8=x4*x4;Pair p{};for(unsigned c=0;c<2;++c){double b[5];for(unsigned j=0;j<5;++j)b[j]=std::fma(x,f[j*2+1][c],f[j*2][c]);p[c]=std::fma(x8,b[4],std::fma(x4,std::fma(x2,b[3],b[2]),std::fma(x2,b[1],b[0])));}return p;}
static std::uint32_t rng=0x461234abU;
static float sample(){rng=1664525U*rng+1013904223U;return float(int(rng>>8)-8388608)/1048576.f;}
template<rt::CachedPower9Evaluation E,rt::CachedChebyshevBackend B>
static void ownerContracts(){
 using C=rt::CachedPower9History<E,B>;using V=typename C::Values;
 if constexpr(E==rt::CachedPower9Evaluation::estrinFma)
  static_assert(C::compiledEvaluationBackend()==rt::CachedChebyshevBackend::portableFma);
 else static_assert(C::compiledEvaluationBackend()==C::compiledBackend());
 auto reader=std::make_unique<Reader>();CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
 typename C::History l,r;CHECK(l.prepare(160,8.f));CHECK(r.prepare(160,8.f));typename C::Histories h{&l,&r};C c;
 const V guard{123.25,-77.5};V out=guard;CHECK(!c.tryRead(h,64.25,out));CHECK(out==guard);CHECK(!c.beginReadSession(h));
 CHECK(c.prepare(h,8.f,*reader));
 rt::ChebyshevSincBasisPlan<9> source;CHECK(source.prepare(*reader));rt::detail::PreparedPower9Fir<> kernel;CHECK(kernel.prepareFromExistingPlan(source));
 CHECK(std::memcmp(c.powerCoefficients().data(),kernel.coefficients().data(),sizeof(kernel.coefficients()))==0);
 auto push=[&](float a,float b){CHECK(l.write(a));CHECK(r.write(b));return c.pushAfterWrite(h);};
 forbid=true;
 for(unsigned mode=0;mode<5;++mode){
  CHECK(l.reset());CHECK(r.reset());CHECK(c.reset(h));
  for(unsigned i=0;i<340;++i){const float v=mode==0?sample():mode==1?0.f:mode==2?0x1p-120f:mode==3?(i%2?8.f:-8.f):float(std::sin(.49*6.283185307179586*i));CHECK(push(v,mode%2?-v:v));}
  const auto scope=c.beginReadSession(h);CHECK(scope.validate());
  for(unsigned centre=32;centre<=126;centre+=7){
   typename rt::detail::PreparedPower9Fir<>::Window window{};
   const unsigned q=centre-31;
   for(unsigned tap=0;tap<64;++tap){window[tap][0]=l.underlying().read(float(tap+q));window[tap][1]=r.underlying().read(float(tap+q));}
   const auto frame=independentFir(c.powerCoefficients(),window);
   for(unsigned phase=0;phase<65;++phase){
    const double fraction=double(phase)/65.,age=double(centre)+fraction,x=2.*(age-double(centre))-1.;
    const auto expected=E==rt::CachedPower9Evaluation::estrinFma?independentEstrin(frame,x):independentHorner(frame,x);
    V direct=guard,tentative=guard;CHECK(c.tryRead(h,age,direct));CHECK(scope.tryReadTentative(age,tentative));
    CHECK(std::memcmp(direct.data(),tentative.data(),sizeof(V))==0);CHECK(std::memcmp(direct.data(),expected.data(),sizeof(V))==0);comparisons+=4;
   }
  }
  for(double age:{-1.,0.,31.9999,127.,160.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){out=guard;CHECK(!scope.tryReadTentative(age,out));CHECK(out==guard);out=guard;CHECK(!c.tryRead(h,age,out));CHECK(out==guard);}
  CHECK(scope.validate());
 }
 forbid=false;
 auto scope=c.beginReadSession(h);CHECK(scope.validate());const auto coefficients=c.powerCoefficients();const auto summary=c.conversionSummary();
 V retained{};CHECK(scope.tryReadTentative(64.25,retained));
 auto checkStream=[&](){V current=guard;CHECK(scope.tryReadTentative(64.25,current));CHECK(std::memcmp(current.data(),retained.data(),sizeof(V))==0);};
 Reader unprepared;CHECK(!c.prepare(h,8.f,unprepared));CHECK(scope.validate());checkStream();CHECK(!c.prepare(h,0.f,*reader));CHECK(scope.validate());checkStream();
 auto missing=h;missing[1]=nullptr;CHECK(!c.prepare(missing,8.f,*reader));CHECK(scope.validate());checkStream();
 CHECK(std::memcmp(coefficients.data(),c.powerCoefficients().data(),sizeof(coefficients))==0);CHECK(std::memcmp(&summary,&c.conversionSummary(),sizeof(summary))==0);
 failNext=true;bool threw=false;try{(void)c.prepare(h,8.f,*reader);}catch(const std::bad_alloc&){threw=true;}CHECK(threw);CHECK(!failNext);CHECK(scope.validate());checkStream();CHECK(std::memcmp(coefficients.data(),c.powerCoefficients().data(),sizeof(coefficients))==0);
 for(int rounding:{FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){CHECK(std::fesetround(rounding)==0);CHECK(!c.prepare(h,8.f,*reader));CHECK(std::fesetround(FE_TONEAREST)==0);CHECK(scope.validate());checkStream();}
 auto wrong=h;std::swap(wrong[0],wrong[1]);CHECK(!c.reset(wrong));CHECK(scope.validate());CHECK(!c.beginReadSession(wrong));
 CHECK(l.write(.125f));CHECK(r.write(-.25f));CHECK(!scope.validate());out=guard;CHECK(!c.tryRead(h,64.25,out));CHECK(out==guard);(void)scope.tryReadTentative(64.25,out);CHECK(!scope.validate());CHECK(c.pushAfterWrite(h));out=guard;CHECK(!scope.tryReadTentative(64.25,out));CHECK(out==guard);
 scope=c.beginReadSession(h);CHECK(scope.validate());CHECK(c.reset(h));out=guard;CHECK(!scope.tryReadTentative(64.25,out));CHECK(out==guard);
 for(unsigned i=0;i<180;++i)CHECK(push(.125f,-.25f));
 scope=c.beginReadSession(h);CHECK(scope.validate());CHECK(c.prepare(h,8.f,*reader));out=guard;CHECK(!scope.tryReadTentative(64.25,out));CHECK(out==guard);
 for(unsigned i=0;i<180;++i)CHECK(push(.125f,-.25f));
 scope=c.beginReadSession(h);CHECK(scope.validate());CHECK(l.reset());CHECK(!scope.validate());CHECK(push(.125f,-.25f));out=guard;CHECK(!scope.tryReadTentative(64.25,out));CHECK(out==guard);
 for(unsigned i=0;i<180;++i)CHECK(push(.125f,-.25f));
 scope=c.beginReadSession(h);CHECK(l.prepare(192,4.f));CHECK(r.prepare(192,4.f));CHECK(!scope.validate());CHECK(c.prepare(h,4.f,*reader));out=guard;CHECK(!scope.tryReadTentative(64.25,out));CHECK(out==guard);
 for(float bad:{std::numeric_limits<float>::denorm_min(),std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),9.f}){
  CHECK(l.reset());CHECK(r.reset());CHECK(c.reset(h));for(unsigned i=0;i<200;++i)CHECK(push(.125f,-.25f));CHECK(!push(bad,.5f));CHECK(!c.beginReadSession(h));out=guard;CHECK(!c.tryRead(h,64.25,out));CHECK(out==guard);
 }
 // An omitted push clears the old frame population, preventing stale support.
 CHECK(l.reset());CHECK(r.reset());CHECK(c.reset(h));for(unsigned i=0;i<200;++i)CHECK(push(.125f,-.25f));CHECK(l.write(.5f));CHECK(r.write(.25f));CHECK(l.write(.5f));CHECK(r.write(.25f));CHECK(c.pushAfterWrite(h));out=guard;CHECK(!c.tryRead(h,64.25,out));CHECK(out==guard);
}
static void atomicFinalGate(){
 using C=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma,2,4,16,32>;
 rt::WindowedSincReader<double,4,16> ref;CHECK(ref.prepare(1.,rt::SincPhaseInterpolation::linear));C::History l,r;CHECK(l.prepare(16,1.f));CHECK(r.prepare(16,1.f));C::Histories h{&l,&r};C c;CHECK(c.prepare(h,1.f,ref));for(unsigned i=0;i<24;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}
 const C::Values guard{123.25,-77.5};
 for(std::uint64_t bits:{UINT64_C(1),UINT64_C(0x8000000000000001),UINT64_C(0x7ff0000000000000),UINT64_C(0x7ff8000000000000),UINT64_C(0x7ff0000000000001)}){
  double bad;std::memcpy(&bad,&bits,sizeof(bad));const auto invalid=[&](const auto&,double)noexcept{return C::Values{1.,bad};};C::Values out=guard;CHECK(!rt::detail::CachedPower9Access::tryRead(c,h,2.5,out,invalid));CHECK(out==guard);
  const auto scope=c.beginReadSession(h);CHECK(scope.validate());CHECK(!rt::detail::CachedPower9Access::tryReadTentative(c,scope,2.5,out,invalid));CHECK(out==guard);
 }
}
static void exhaustionAndReferenceTypes(){
 using Tiny=rt::CachedPower9History<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma,4,16,32,std::uint64_t,unsigned char>;
 rt::WindowedSincReader<double,4,16> ref;CHECK(ref.prepare(1.,rt::SincPhaseInterpolation::linear));Tiny::History l,r;CHECK(l.prepare(16,1.f));CHECK(r.prepare(16,1.f));Tiny::Histories h{&l,&r};Tiny c;CHECK(c.prepare(h,1.f,ref));
 for(unsigned i=0;i<24;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}
 const auto old=c.beginReadSession(h);CHECK(old.validate());for(unsigned i=0;i<228;++i)CHECK(c.reset(h));
 for(unsigned i=0;i<2;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}const auto last=c.beginReadSession(h);CHECK(last.validate());CHECK(c.reset(h));CHECK(!old.validate());CHECK(!last.validate());
 for(unsigned i=0;i<32;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}
 Tiny::Values out{1.,2.},guard=out;CHECK(!last.tryReadTentative(2.5,out));CHECK(out==guard);CHECK(c.tryRead(h,2.5,out));CHECK(!c.beginReadSession(h));CHECK(c.prepare(h,1.f,ref));CHECK(!c.beginReadSession(h));
 // All three existing reference export paths instantiate without a second bank.
 rt::PreparedFloatDeltaSincReader<double,4,16,8> delta;CHECK(delta.prepare(1.,rt::SincPhaseInterpolation::linear,rt::SincFloatDeltaPolicy::roundToNearestLifetime));CHECK(c.prepare(h,1.f,delta));
 using RawTiny=rt::CachedPower9History<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::portableFma,4,16,32,unsigned char>;
 RawTiny::History a,b;CHECK(a.prepare(16,1.f));CHECK(b.prepare(16,1.f));RawTiny::Histories owners{&a,&b};RawTiny raw;CHECK(raw.prepare(owners,1.f,ref));while(a.epoch()!=255){CHECK(a.write(.25f));CHECK(b.write(-.125f));CHECK(raw.pushAfterWrite(owners));}CHECK(!a.write(.5f));CHECK(!b.write(.5f));CHECK(!a.reset());CHECK(!a.prepare(16,1.f));
}

// Derive monomials from T_n=2*x*T_(n-1)-T_(n-2), independently of the
// conversion table. Dyadic single-basis sources make every expected product
// exact in binary64, so the check does not depend on long-double width.
static void conversionAndSetupGuards(){
 using K=rt::detail::PreparedPower9Fir<4>;
 std::array<std::array<int,10>,10> t{};t[0][0]=1;t[1][1]=1;
 for(unsigned k=2;k<10;++k)for(unsigned j=0;j<10;++j)
  t[k][j]=2*(j?t[k-1][j-1]:0)-t[k-2][j];
 K k;
 for(unsigned basis=0;basis<10;++basis){
  K::Coefficients c{};
  for(unsigned tap=0;tap<4;++tap)c[tap][basis]=std::ldexp(tap%2?-1.:1.,-int(tap+3));
  CHECK(k.prepare(c));
  for(unsigned tap=0;tap<4;++tap)for(unsigned j=0;j<10;++j)
   CHECK(k.coefficients()[tap][j]==double(t[basis][j])*c[tap][basis]);
 }
 K::Coefficients c{};c[0][0]=1.;CHECK(k.prepare(c));
 const auto before=k.coefficients();const auto report=k.summary();
 auto intact=[&](){CHECK(std::memcmp(before.data(),k.coefficients().data(),sizeof(before))==0);CHECK(std::memcmp(&report,&k.summary(),sizeof(report))==0);};
 // Construct rejected IEEE representations by memcpy; a floating comparison
 // would erase the subnormal witness on an ARM thread with FZ enabled.
 for(std::uint64_t bits:{UINT64_C(1),UINT64_C(0x8000000000000001),UINT64_C(0x7ff0000000000000),UINT64_C(0x7ff8000000000000),UINT64_C(0x7ff0000000000001)}){
  auto bad=c;std::memcpy(&bad[3][9],&bits,sizeof(bits));CHECK(!k.prepare(bad));intact();
 }
 for(double bad:{0x1p-801,0x1p801}){auto input=c;input[1][7]=bad;CHECK(!k.prepare(input));intact();}
 for(int rounding:{FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){CHECK(std::fesetround(rounding)==0);CHECK(!k.prepare(c));CHECK(std::fesetround(FE_TONEAREST)==0);intact();}
 for(double edge:{0x1p-800,0x1p800}){auto input=c;input[1][7]=edge;CHECK(k.prepare(input));CHECK(std::isnormal(k.summary().powerL1));}
}

template<rt::CachedPower9Evaluation E,rt::CachedChebyshevBackend B>
static void readyPlanSetup(){
 using C=rt::CachedPower9History<E,B,4,16,32>;
 using Plan=rt::ChebyshevSincBasisPlan<9,4,16,32>;
 rt::WindowedSincReader<double,4,16> reference;CHECK(reference.prepare(1.,rt::SincPhaseInterpolation::linear));
 Plan source,copy,cold;CHECK(source.prepare(reference));CHECK(copy.prepare(source));
 const auto coefficients=copy.coefficients();const auto sum=copy.absoluteCoefficientSum();
 CHECK(!copy.prepare(cold));CHECK(copy.ready());CHECK(copy.absoluteCoefficientSum()==sum);CHECK(std::memcmp(coefficients.data(),copy.coefficients().data(),sizeof(coefficients))==0);
 CHECK(copy.prepare(copy));CHECK(std::memcmp(coefficients.data(),copy.coefficients().data(),sizeof(coefficients))==0);
 typename C::History left,right;CHECK(left.prepare(16,1.f));CHECK(right.prepare(16,1.f));typename C::Histories h{&left,&right};
 C projected,direct;CHECK(projected.prepare(h,1.f,copy));CHECK(direct.prepare(h,1.f,reference));
 CHECK(std::memcmp(projected.powerCoefficients().data(),direct.powerCoefficients().data(),sizeof(projected.powerCoefficients()))==0);
 for(unsigned i=0;i<40;++i){CHECK(left.write(float(int(i%7)-3)/4.f));CHECK(right.write(float(int(i%5)-2)/4.f));CHECK(projected.pushAfterWrite(h));CHECK(direct.pushAfterWrite(h));}
 const auto session=projected.beginReadSession(h);CHECK(session.validate());
 for(double age:{2.25,7.5,12.75}){typename C::Values p{},d{};CHECK(projected.tryRead(h,age,p));CHECK(direct.tryRead(h,age,d));CHECK(std::memcmp(p.data(),d.data(),sizeof(p))==0);}
 CHECK(!projected.prepare(h,1.f,cold));CHECK(session.validate());
}

int main(){
 CHECK(std::fegetround()==FE_TONEAREST);
 std::uint64_t savedFPCR=0;
#if defined(__aarch64__)
 asm volatile("mrs %0, fpcr":"=r"(savedFPCR));
#endif
 for(unsigned fz=0;fz<2;++fz){
#if defined(__aarch64__)
  const auto fpcr=(savedFPCR&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);asm volatile("msr fpcr, %0"::"r"(fpcr));
#endif
 ownerContracts<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma>();
 ownerContracts<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::neon>();
 ownerContracts<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::portableFma>();
 ownerContracts<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::neon>();
 exhaustionAndReferenceTypes();atomicFinalGate();conversionAndSetupGuards();
 readyPlanSetup<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma>();
 readyPlanSetup<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::neon>();
 readyPlanSetup<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::portableFma>();
 readyPlanSetup<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::neon>();
 }
#if defined(__aarch64__)
 asm volatile("msr fpcr, %0"::"r"(savedFPCR));
#else
 (void)savedFPCR;
#endif
 CHECK(processingAllocations==0);
 std::printf("{\"pass\":true,\"checks\":%zu,\"channel_comparisons\":%zu,\"processing_allocations\":%zu,\"power_owner_bytes\":%zu,\"ordinary_cache_bytes\":%zu,\"power_session_bytes\":%zu,\"performance_measured\":false}\n",checks,comparisons,processingAllocations,sizeof(Default),sizeof(rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>),sizeof(Default::ReadSession));
}
