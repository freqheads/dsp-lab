#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <array>
#include <cerrno>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>
namespace rt=dsp_lab::runtime;
static std::size_t checks=0,comparisons=0,processingAllocations=0;
static bool forbid=false,failNext=false;
[[gnu::noinline]] void* operator new(std::size_t n){if(forbid)++processingAllocations;if(failNext){failNext=false;throw std::bad_alloc();}if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
[[gnu::noinline]] void* operator new[](std::size_t n){return ::operator new(n);}
[[gnu::noinline]] void operator delete(void*p)noexcept{std::free(p);}[[gnu::noinline]] void operator delete[](void*p)noexcept{std::free(p);}
[[gnu::noinline]] void operator delete(void*p,std::size_t)noexcept{std::free(p);}[[gnu::noinline]] void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line%d %s check%zu\n",__LINE__,#x,checks);std::exit(2);}}while(0)
static std::uint64_t rng=0x87311abcddcaULL;
static float sample(){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return float(int(rng%1023)-511)/2048.f;}
static std::uint64_t fpsr(){
#if defined(__aarch64__)
 std::uint64_t x;asm volatile("mrs %0, fpsr":"=r"(x));return x;
#else
 return std::uint64_t(std::fetestexcept(FE_ALL_EXCEPT));
#endif
}
static void clearFlags(){std::feclearexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
 asm volatile("msr fpsr, %0"::"r"(std::uint64_t(0)));
#endif
}
template<rt::CachedChebyshevPrecision Precision,rt::CachedChebyshevBackend Backend>
void mainKernel(){
 using Cache=rt::CachedChebyshevHistory<9,Precision,Backend>;
 using Values=typename Cache::Values;using History=typename Cache::History;
 auto reader=std::make_unique<rt::FloatStoredSincReader<double,64,1024,256>>();CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
 History left,right;CHECK(left.prepare(160,8.f));CHECK(right.prepare(160,8.f));typename Cache::Histories h{&left,&right};Cache cache;
 CHECK(!cache.beginReadSession(h));CHECK(cache.prepare(h,8.f,*reader));
 forbid=true;
 for(unsigned i=0;i<340;++i){CHECK(left.write(sample()));CHECK(right.write(sample()));CHECK(cache.pushAfterWrite(h));}
 for(unsigned pass=0;pass<20;++pass){
  const auto session=cache.beginReadSession(h);CHECK(bool(session));
  for(unsigned q=0;q<450;++q){
   const double age=double(q%190)+double((q*17)%127)/127.;Values a{123.25,-432.5},b=a;
   const bool old=cache.tryRead(h,age,a),fast=session.tryReadTentative(age,b);CHECK(old==fast);CHECK(session.validate());CHECK(std::memcmp(a.data(),b.data(),sizeof(a))==0);comparisons+=2;
  }
  CHECK(left.write(sample()));CHECK(right.write(sample()));CHECK(cache.pushAfterWrite(h));
  Values sentinel{13.,-17.},out=sentinel;CHECK(!session.validate());CHECK(!session.tryReadTentative(64.5,out));CHECK(out==sentinel);
 }
 forbid=false;
 auto valid=cache.beginReadSession(h);CHECK(valid.validate());
 {typename Cache::ReadSession empty;Values guard{41.,-43.},out=guard;CHECK(!empty.validate());CHECK(!empty.tryReadTentative(64.5,out));CHECK(out==guard);const auto copied=valid;CHECK(copied.validate());
  for(double bad:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity()}){Values a=guard,b=guard;CHECK(!cache.tryRead(h,bad,a));CHECK(!valid.tryReadTentative(bad,b));CHECK(std::memcmp(a.data(),b.data(),sizeof(a))==0);CHECK(a==guard);comparisons+=2;}}
 // Invalid or throwing setup does not mutate the previous cache or token.
 CHECK(!cache.prepare(h,0.f,*reader));CHECK(valid.validate());
 failNext=true;bool threw=false;try{cache.prepare(h,8.f,*reader);}catch(const std::bad_alloc&){threw=true;}CHECK(threw);CHECK(!failNext);CHECK(valid.validate());
 Values before{},after{};CHECK(valid.tryReadTentative(64.25,before));CHECK(cache.tryRead(h,64.25,after));CHECK(std::memcmp(before.data(),after.data(),sizeof(before))==0);
 typename Cache::Histories wrong{&right,&left};CHECK(!cache.reset(wrong));CHECK(valid.validate());CHECK(!cache.beginReadSession(wrong));
 // Raw-only updates leave previous cached values TENTATIVE but invalidate the
 // final owner/epoch commit guard, even with no cache push/token mutation.
 CHECK(left.write(.125f));CHECK(right.write(-.25f));CHECK(!valid.validate());
 Values a{1.,2.};(void)valid.tryReadTentative(64.5,a);CHECK(!valid.validate());CHECK(cache.pushAfterWrite(h));CHECK(!valid.tryReadTentative(64.5,a));
 auto resetScope=cache.beginReadSession(h);CHECK(resetScope.validate());CHECK(cache.reset(h));CHECK(!resetScope.validate());CHECK(!resetScope.tryReadTentative(64.5,a));
 for(unsigned i=0;i<180;++i){CHECK(left.write(sample()));CHECK(right.write(sample()));CHECK(cache.pushAfterWrite(h));}
 auto prepareScope=cache.beginReadSession(h);CHECK(prepareScope.validate());CHECK(cache.prepare(h,8.f,*reader));CHECK(!prepareScope.validate());CHECK(!prepareScope.tryReadTentative(64.5,a));
 for(unsigned i=0;i<180;++i){CHECK(left.write(sample()));CHECK(right.write(sample()));CHECK(cache.pushAfterWrite(h));}
 auto rawResetScope=cache.beginReadSession(h);CHECK(rawResetScope.validate());CHECK(left.reset());CHECK(!rawResetScope.validate());CHECK(left.write(.125f));CHECK(right.write(.25f));CHECK(cache.pushAfterWrite(h));CHECK(!rawResetScope.tryReadTentative(64.5,a));
 for(unsigned i=0;i<180;++i){CHECK(left.write(sample()));CHECK(right.write(sample()));CHECK(cache.pushAfterWrite(h));}
 auto oldCapacity=cache.beginReadSession(h);CHECK(oldCapacity.validate());CHECK(left.prepare(192,4.f));CHECK(right.prepare(192,4.f));CHECK(!oldCapacity.validate());CHECK(cache.prepare(h,4.f,*reader));CHECK(!oldCapacity.tryReadTentative(140.,a));
 // Subnormal/unsafe raw data, zero channels and discontinuities preserve exact
 // old false/fallback decisions. No read result is published without validate.
 for(unsigned mode=0;mode<4;++mode){
  for(unsigned i=0;i<240;++i){
   const float v=mode==0?0.f:mode==1?0x1p-130f:mode==2?0x1p-80f:sample();
   CHECK(left.write(v));CHECK(right.write(-v));(void)cache.pushAfterWrite(h);
  }
  const auto quiet=cache.beginReadSession(h);CHECK(bool(quiet)==(mode!=1));
  for(double age:{32.,32.125,64.5,126.75}){Values x{123.,-77.},y=x;CHECK(cache.tryRead(h,age,x)==quiet.tryReadTentative(age,y));CHECK(std::memcmp(x.data(),y.data(),sizeof(x))==0);CHECK(quiet.validate()==(mode!=1));comparisons+=2;}
 }
 // The same prepared frames/phase expressions are compared under the host's
 // four rounding modes and, on ARM64, FZ0/FZ1. This does not promise traps.
 std::uint64_t savedFPCR=0,savedFPSR=fpsr();
#if defined(__aarch64__)
 asm volatile("mrs %0, fpcr":"=r"(savedFPCR));
#endif
 const int initialRound=std::fegetround();
 for(unsigned fz=0;fz<2;++fz){
#if defined(__aarch64__)
  const auto fpcr=(savedFPCR&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);asm volatile("msr fpcr, %0"::"r"(fpcr));
#endif
  for(int rounding:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){CHECK(std::fesetround(rounding)==0);
   const auto scope=cache.beginReadSession(h);CHECK(scope.validate());
   for(double age:{32.,32.125,64.5,126.75,190.,-1.}){
    Values x{91.,-93.},y=x;errno=73;clearFlags();bool p=cache.tryRead(h,age,x);const int oldErrno=errno;const auto oldFlags=fpsr();
    errno=73;clearFlags();bool q=scope.tryReadTentative(age,y);CHECK(scope.validate());const int newErrno=errno;const auto newFlags=fpsr();
    CHECK(p==q);CHECK(std::memcmp(x.data(),y.data(),sizeof(x))==0);CHECK(oldErrno==newErrno);CHECK(oldFlags==newFlags);comparisons+=2;
   }
  }
 }
 CHECK(std::fesetround(initialRound)==0);
#if defined(__aarch64__)
 asm volatile("msr fpcr, %0"::"r"(savedFPCR));asm volatile("msr fpsr, %0"::"r"(savedFPSR));
#else
 (void)savedFPCR;(void)savedFPSR;
#endif
}
static void exhaustionAndGeneric(){
 using Tiny=rt::CachedChebyshevHistory<3,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma,2,4,16,32,std::uint64_t,unsigned char>;
 rt::WindowedSincReader<double,4,16> reference;CHECK(reference.prepare(1.,rt::SincPhaseInterpolation::linear));Tiny::History l,r;CHECK(l.prepare(16,1.f));CHECK(r.prepare(16,1.f));Tiny::Histories h{&l,&r};Tiny cache;CHECK(cache.prepare(h,1.f,reference));
 for(unsigned i=0;i<24;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(cache.pushAfterWrite(h));}
 auto old=cache.beginReadSession(h);CHECK(old.validate());for(unsigned i=0;i<228;++i)CHECK(cache.reset(h));
 for(unsigned i=0;i<2;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(cache.pushAfterWrite(h));}
 const auto last=cache.beginReadSession(h);CHECK(last.validate());Tiny::Values a{},b{};CHECK(last.tryReadTentative(2.5,a));CHECK(cache.tryRead(h,2.5,b));CHECK(a==b);
 CHECK(cache.reset(h));CHECK(!last.validate());CHECK(!old.validate());
 for(unsigned i=0;i<32;++i){CHECK(l.write(.25f));CHECK(r.write(-.125f));CHECK(cache.pushAfterWrite(h));}
 CHECK(cache.tryRead(h,2.5,b));CHECK(!cache.beginReadSession(h));CHECK(!last.tryReadTentative(2.5,a));CHECK(cache.prepare(h,1.f,reference));CHECK(!cache.beginReadSession(h));
 using Three=rt::CachedChebyshevHistory<3,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::neon,3,4,16,32>;
 std::array<Three::History,3> raw;for(auto& x:raw)CHECK(x.prepare(32,1.f));Three::Histories owners{&raw[0],&raw[1],&raw[2]};Three three;CHECK(three.prepare(owners,1.f,reference));
 for(unsigned i=0;i<40;++i){for(unsigned c=0;c<3;++c)CHECK(raw[c].write(float(c+1)*.125f));CHECK(three.pushAfterWrite(owners));}
 const auto scope=three.beginReadSession(owners);CHECK(scope.validate());Three::Values x{},y{};CHECK(three.tryRead(owners,8.5,x));CHECK(scope.tryReadTentative(8.5,y));CHECK(x==y);CHECK(scope.validate());comparisons+=3;
}
int main(){
 mainKernel<rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>();
 mainKernel<rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::neon>();
 mainKernel<rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::portableFma>();
 mainKernel<rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::neon>();
 exhaustionAndGeneric();CHECK(processingAllocations==0);
 std::printf("{\"pass\":true,\"checks\":%zu,\"channel_comparisons\":%zu,\"processing_allocations\":%zu,\"token_exhaustion\":true,\"failed_prepare_preserves_sessions\":true,\"rounding_FZ_errno_FPSR_exact\":true}\n",checks,comparisons,processingAllocations);
}
