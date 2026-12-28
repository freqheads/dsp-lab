// SPDX-License-Identifier: MIT
// Borrowed paired cache view: numerical, lifecycle and allocation contracts.
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include "allocation_test_attributes.hpp"
#include <algorithm>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
namespace rt=dsp_lab::runtime;
template<std::size_t D,std::size_t C> using Basis=std::array<std::array<double,C>,D+1>;
static std::size_t checks=0,comparisons=0,processingAllocations=0;
static bool forbid=false,failNext=false;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){if(forbid)++processingAllocations;if(failNext){failNext=false;throw std::bad_alloc();}if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void*p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void*p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void*p,std::size_t)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line%d %s\n",__LINE__,#x);std::exit(2);}}while(0)
using Scalar=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>;
using Neon=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::neon>;
using Values=Scalar::Values;
using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
template<class C,class=void>struct CanBorrowRvalue:std::false_type{};
template<class C>struct CanBorrowRvalue<C,std::void_t<decltype(std::declval<const C&&>().beginPairedEvaluationView(std::declval<const typename C::Histories&>()))>>:std::true_type{};
static_assert(!CanBorrowRvalue<Scalar>::value);
static double maxIncrement=0.,maxReader=0.;
static constexpr double readerGate=1.263733e-5+1.e-10;
static Values ordinary(const Basis<9,2>&a,double x){
 Values out{},b1{},b2{};
 for(unsigned c=0;c<2;++c){for(unsigned k=9;k>0;--k){const double b=std::fma(2.*x,b1[c],a[k][c])-b2[c];b2[c]=b1[c];b1[c]=b;}
  out[c]=std::fma(x,b1[c],a[0][c])-b2[c];}return out;
}
static void arithmetic(){
 // These test the final normal-or-zero gate independently of raw-history
 // certification. Actual float raw histories cannot inject arbitrary doubles.
 using A=Basis<9,2>;const Values sentinel{123.,-77.};
 for(double value:{0.,-0.,std::numeric_limits<double>::min(),-std::numeric_limits<double>::min(),1.,-1.}){
  A a{};a[0]={value,-value};Values s=sentinel,n=sentinel;
  CHECK((rt::detail::tryPairedCachedChebyshevEvaluate<9,2,rt::CachedChebyshevBackend::portableFma>(a,0.,s)));
  CHECK((rt::detail::tryPairedCachedChebyshevEvaluate<9,2,rt::CachedChebyshevBackend::neon>(a,0.,n)));
  CHECK(s==a[0]);CHECK(std::memcmp(s.data(),n.data(),sizeof(s))==0);
 }
 for(double value:{std::numeric_limits<double>::denorm_min(),-std::numeric_limits<double>::denorm_min(),std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
  A a{};a[0]={1.,value};Values s=sentinel,n=sentinel;
  CHECK((!rt::detail::tryPairedCachedChebyshevEvaluate<9,2,rt::CachedChebyshevBackend::portableFma>(a,0.,s)));
  CHECK((!rt::detail::tryPairedCachedChebyshevEvaluate<9,2,rt::CachedChebyshevBackend::neon>(a,0.,n)));
  CHECK(s==sentinel);CHECK(n==sentinel); // whole output, including normal lane
 }
 for(double scale:{1.,0x1p-80,0x1p-500})for(double x0:{-1.,-.999,-.5,0.,.5,.999,1.}){
  A a{};for(unsigned k=1;k<=9;++k){a[k][0]=scale*(k%2?-1.:1.)/double(k);a[k][1]=-a[k][0];}
  const auto zero=ordinary(a,x0);for(unsigned c=0;c<2;++c)a[0][c]=-zero[c];
  for(double x:{std::nextafter(x0,-1.),x0,std::nextafter(x0,1.)}){
   Values s{},n{};CHECK((rt::detail::tryPairedCachedChebyshevEvaluate<9,2,rt::CachedChebyshevBackend::portableFma>(a,x,s)));
   CHECK((rt::detail::tryPairedCachedChebyshevEvaluate<9,2,rt::CachedChebyshevBackend::neon>(a,x,n)));
   CHECK(std::memcmp(s.data(),n.data(),sizeof(s))==0);
   const auto old=ordinary(a,x);for(unsigned c=0;c<2;++c){double l1=0.;for(const auto&v:a)l1+=std::abs(v[c]);
    CHECK(std::abs(s[c]-old[c])<=128.*std::numeric_limits<double>::epsilon()*l1+512.*std::numeric_limits<double>::denorm_min());++comparisons;}
  }
 }
}
template<std::size_t Degree> static void degreeEnds(){
 Basis<Degree,2> a{};
 for(std::size_t k=0;k<=Degree;++k){a[k][0]=(k%2?-1.:1.)/double(k+1);a[k][1]=-a[k][0];}
 for(double x:{-1.,-.999,-.5,0.,.5,.999,1.}){
  Values scalar{},neon{};
  CHECK((rt::detail::tryPairedCachedChebyshevEvaluate<Degree,2,rt::CachedChebyshevBackend::portableFma>(a,x,scalar)));
  CHECK((rt::detail::tryPairedCachedChebyshevEvaluate<Degree,2,rt::CachedChebyshevBackend::neon>(a,x,neon)));
  CHECK(std::memcmp(scalar.data(),neon.data(),sizeof(scalar))==0);
  // Independent forward Chebyshev-polynomial sum, not the paired recurrence.
  Values expected=a[0];double t0=1.,t1=x,l1=0.;
  for(std::size_t k=1;k<=Degree;++k){
   const double term=k==1?t1:2.*x*t1-t0;
   for(std::size_t c=0;c<2;++c)expected[c]+=a[k][c]*term;
   if(k>1){t0=t1;t1=term;}
  }
  for(const auto& v:a)l1+=std::abs(v[0])+std::abs(v[1]);
  for(std::size_t c=0;c<2;++c)CHECK(std::abs(scalar[c]-expected[c])<=128.*std::numeric_limits<double>::epsilon()*l1);
 }
}
static void actualCache(){
 auto reader=std::make_unique<Reader>();CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
 Scalar::History left,right;CHECK(left.prepare(160,8.f));CHECK(right.prepare(160,8.f));Scalar::Histories h{&left,&right};
 Scalar scalar;Neon neon;CHECK(!scalar.beginPairedEvaluationView(h));CHECK(scalar.prepare(h,8.f,*reader));CHECK(neon.prepare(h,8.f,*reader));
 auto push=[&](float a,float b){CHECK(left.write(a));CHECK(right.write(b));const bool s=scalar.pushAfterWrite(h),n=neon.pushAfterWrite(h);CHECK(s==n);return s;};
 auto reset=[&](){CHECK(left.reset());CHECK(right.reset());CHECK(scalar.reset(h));CHECK(neon.reset(h));};
 const Values sentinel{123.25,-77.5};std::uint32_t rng=0x390abd71U;
 forbid=true;
 for(unsigned mode=0;mode<9;++mode){
  reset();for(unsigned i=0;i<340;++i){rng=1664525U*rng+1013904223U;const double pi=3.141592653589793238462643383279502884;
   const double v=mode==0?double(int(rng>>8)-8388608)/1048576.:mode==1?8.:mode==2?(i%2?8.:-8.):
     mode==3?(i%67==31?8.:0.):mode==4?8.*std::sin(2.*pi*.49*i):mode==5?0x1p-80*std::sin(2.*pi*.49*i):
     mode==6?0x1p-120*(i%2?1.:-1.):mode==7?0.:8.*std::sin(2.*pi*.41*i);
   CHECK(push(float(v),float((mode%2?-1.:1.)*v)));
  }
  const auto s=scalar.beginPairedEvaluationView(h);const auto n=neon.beginPairedEvaluationView(h);
  const auto old=scalar.beginReadSession(h);CHECK(s.validate());CHECK(n.validate());CHECK(old.validate());
  for(unsigned centre=32;centre<=126;centre+=7)for(unsigned phase=0;phase<257;++phase){
   const double age=double(centre)+double(phase)/257.;Values a=sentinel,b=sentinel,o=sentinel,original=sentinel;
   CHECK(s.tryReadTentative(age,a));CHECK(n.tryReadTentative(age,b));CHECK(old.tryReadTentative(age,o));
   CHECK(std::memcmp(a.data(),b.data(),sizeof(a))==0); // actual scalar/NEON frames + evaluator
   for(unsigned c=0;c<2;++c){CHECK(reader->readHistory(h[c]->underlying(),160,age,original[c]));
    const double increment=std::abs(a[c]-o[c]);maxIncrement=std::max(maxIncrement,increment);
    // The direct basis tests bound incremental cancellation error; this
    // integrated check retains the declared original-reader absolute gate.
    const double e=std::abs(a[c]-original[c]);maxReader=std::max(maxReader,e);CHECK(e<readerGate);++comparisons;
   }
  }
  for(double age:{-1.,0.,31.9999,127.,160.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
   Values a=sentinel,b=sentinel;CHECK(!s.tryReadTentative(age,a));CHECK(!n.tryReadTentative(age,b));CHECK(a==sentinel);CHECK(b==sentinel);
  }
  CHECK(s.validate());CHECK(n.validate());CHECK(old.validate());
 }
 forbid=false;
 auto scope=scalar.beginPairedEvaluationView(h);auto legacy=scalar.beginReadSession(h);CHECK(scope.validate());
 {Scalar::PairedEvaluationView empty;Values out=sentinel;CHECK(!empty);CHECK(!empty.validate());CHECK(!empty.tryReadTentative(64.5,out));CHECK(out==sentinel);const auto copy=scope;CHECK(copy.validate());}
 CHECK(!scalar.prepare(h,0.f,*reader));CHECK(scope.validate());
 failNext=true;bool threw=false;try{scalar.prepare(h,8.f,*reader);}catch(const std::bad_alloc&){threw=true;}CHECK(threw);CHECK(!failNext);CHECK(scope.validate());
 auto wrong=h;std::swap(wrong[0],wrong[1]);CHECK(!scalar.beginPairedEvaluationView(wrong));CHECK(!scalar.reset(wrong));CHECK(scope.validate());
 // Raw-only writes invalidate final commit, while tentative queries may still
 // access the same old frame exactly as ordinary ReadSession permits.
 CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(!scope.validate());CHECK(!legacy.validate());
 Values staged=sentinel;(void)scope.tryReadTentative(64.5,staged);CHECK(!scope.validate());
 CHECK(scalar.pushAfterWrite(h));staged=sentinel;CHECK(!scope.tryReadTentative(64.5,staged));CHECK(staged==sentinel);
 scope=scalar.beginPairedEvaluationView(h);CHECK(scope.validate());CHECK(scalar.reset(h));staged=sentinel;CHECK(!scope.tryReadTentative(64.5,staged));CHECK(staged==sentinel);
 for(unsigned i=0;i<180;++i){CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(scalar.pushAfterWrite(h));}
 scope=scalar.beginPairedEvaluationView(h);CHECK(scope.validate());CHECK(scalar.prepare(h,8.f,*reader));CHECK(!scope.validate());staged=sentinel;CHECK(!scope.tryReadTentative(64.5,staged));CHECK(staged==sentinel);
 for(unsigned i=0;i<180;++i){CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(scalar.pushAfterWrite(h));}
 scope=scalar.beginPairedEvaluationView(h);CHECK(scope.validate());CHECK(left.reset());CHECK(!scope.validate());CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(scalar.pushAfterWrite(h));staged=sentinel;CHECK(!scope.tryReadTentative(64.5,staged));CHECK(staged==sentinel);
 for(unsigned i=0;i<180;++i){CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(scalar.pushAfterWrite(h));}
 scope=scalar.beginPairedEvaluationView(h);CHECK(left.prepare(192,4.f));CHECK(right.prepare(192,4.f));CHECK(!scope.validate());CHECK(scalar.prepare(h,4.f,*reader));staged=sentinel;CHECK(!scope.tryReadTentative(64.5,staged));CHECK(staged==sentinel);
 for(float bad:{std::numeric_limits<float>::denorm_min(),std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),9.f}){
  CHECK(left.reset());CHECK(right.reset());CHECK(scalar.reset(h));for(unsigned i=0;i<200;++i){CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(scalar.pushAfterWrite(h));}
  CHECK(left.write(bad));CHECK(right.write(.5f));CHECK(!scalar.pushAfterWrite(h));const auto unsafe=scalar.beginPairedEvaluationView(h);CHECK(!unsafe.validate());staged=sentinel;CHECK(!unsafe.tryReadTentative(64.5,staged));CHECK(staged==sentinel);
 }
 // Same raw owner in both lanes retains the existing sameOwners contract.
 Scalar duplicate;Scalar::Histories same{&left,&left};CHECK(left.reset());CHECK(duplicate.prepare(same,4.f,*reader));
 for(unsigned i=0;i<200;++i){CHECK(left.write(.25f));CHECK(duplicate.pushAfterWrite(same));}
 const auto both=duplicate.beginPairedEvaluationView(same);CHECK(both.validate());Values out{};CHECK(both.tryReadTentative(64.5,out));CHECK(out[0]==out[1]);
 using Float=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::portableFma>;
 Float f;CHECK(f.prepare(same,4.f,*reader));CHECK(!f.beginPairedEvaluationView(same)); // explicit double-only alternate
}
static void tokenExhaustion(){
 using Tiny=rt::CachedChebyshevHistory<3,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma,2,4,16,32,std::uint64_t,unsigned char>;
 rt::WindowedSincReader<double,4,16> ref;CHECK(ref.prepare(1.,rt::SincPhaseInterpolation::linear));Tiny::History l,r;CHECK(l.prepare(16,1.f));CHECK(r.prepare(16,1.f));Tiny::Histories h{&l,&r};Tiny c;CHECK(c.prepare(h,1.f,ref));
 for(unsigned i=0;i<24;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}
 const auto old=c.beginPairedEvaluationView(h);CHECK(old.validate());for(unsigned i=0;i<228;++i)CHECK(c.reset(h));
 for(unsigned i=0;i<2;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}
 const auto last=c.beginPairedEvaluationView(h);CHECK(last.validate());CHECK(c.reset(h));CHECK(!last.validate());CHECK(!old.validate());
 for(unsigned i=0;i<32;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(c.pushAfterWrite(h));}
 Tiny::Values out{1.,2.},sentinel=out;CHECK(!last.tryReadTentative(2.5,out));CHECK(out==sentinel);CHECK(c.tryRead(h,2.5,out));CHECK(!c.beginPairedEvaluationView(h));CHECK(c.prepare(h,1.f,ref));CHECK(!c.beginPairedEvaluationView(h));
}
int main(){
 CHECK(std::fegetround()==FE_TONEAREST);
#if defined(__aarch64__)
 std::uint64_t fpcr;asm volatile("mrs %0, fpcr":"=r"(fpcr));CHECK((fpcr&(std::uint64_t(1)<<24))==0);
#endif
 arithmetic();degreeEnds<1>();degreeEnds<16>();actualCache();tokenExhaustion();CHECK(processingAllocations==0);
 std::printf("{\"pass\":true,\"checks\":%zu,\"channel_comparisons\":%zu,\"max_abs_increment\":%.17g,\"max_original_reader_error\":%.17g,\"processing_allocations\":%zu,\"performance_measured\":false}\n",checks,comparisons,maxIncrement,maxReader,processingAllocations);
}
