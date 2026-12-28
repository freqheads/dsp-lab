// SPDX-License-Identifier: MIT
// Same source compiled against baseline/overlay; exact records, not tolerances.
#if DSP_LAB_TEST_INCLUDE_POWER
#include <dsp_lab/runtime_cached_power9_history.hpp>
#else
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#endif
#include <cfenv>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <type_traits>
namespace rt=dsp_lab::runtime;
static FILE* stream=nullptr;
template<class T>static void emit(const T& value){if(std::fwrite(&value,sizeof(T),1,stream)!=1)std::abort();}
static std::uint64_t fpFlags(){
#if defined(__aarch64__)
 std::uint64_t value;asm volatile("mrs %0, fpsr":"=r"(value));return value;
#else
 return std::fetestexcept(FE_ALL_EXCEPT);
#endif
}
static void clearFlags(){std::feclearexcept(FE_ALL_EXCEPT);
#if defined(__aarch64__)
 asm volatile("msr fpsr, %0"::"r"(std::uint64_t(0)));
#endif
}
template<rt::CachedChebyshevPrecision P,rt::CachedChebyshevBackend B>
static void capture(){
 using C=rt::CachedChebyshevHistory<9,P,B>;using V=typename C::Values;
 emit(sizeof(C));emit(alignof(C));emit(sizeof(typename C::ReadSession));emit(alignof(typename C::ReadSession));
 emit(sizeof(typename C::Plan));emit(std::is_copy_constructible_v<C>);emit(std::is_move_constructible_v<C>);emit(std::is_standard_layout_v<C>);
 auto reader=std::make_unique<rt::FloatStoredSincReader<double,64,1024,256>>();emit(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
 typename C::History l,r;emit(l.prepare(160,8.f));emit(r.prepare(160,8.f));typename C::Histories h{&l,&r};C c;emit(c.prepare(h,8.f,*reader));emit(c.derivedBytes());
 std::uint32_t rng=0x461234abU;
 for(unsigned i=0;i<340;++i){rng=1664525U*rng+1013904223U;const float a=float(int(rng>>8)-8388608)/1048576.f;emit(l.write(a));emit(r.write(i%5?0x1p-80f:-a));emit(c.pushAfterWrite(h));}
 std::uint64_t saved=0;
#if defined(__aarch64__)
 asm volatile("mrs %0, fpcr":"=r"(saved));
#endif
 const int rounding=std::fegetround();
 for(unsigned fz=0;fz<2;++fz){
#if defined(__aarch64__)
 const auto selected=(saved&~(std::uint64_t(1)<<24))|(std::uint64_t(fz)<<24);asm volatile("msr fpcr, %0"::"r"(selected));
#endif
 for(int round:{FE_TONEAREST,FE_UPWARD,FE_DOWNWARD,FE_TOWARDZERO}){emit(std::fesetround(round));const auto session=c.beginReadSession(h);emit(bool(session));
  for(unsigned i=0;i<257;++i){const double age=double(20+i%120)+double((i*17)%127)/127.;V a{123.25,-77.5},b=a;
   clearFlags();errno=73;emit(c.tryRead(h,age,a));const auto oldFlags=fpFlags();const int oldErrno=errno;emit(a);emit(oldFlags);emit(oldErrno);
   clearFlags();errno=73;emit(session.tryReadTentative(age,b));const auto newFlags=fpFlags();const int newErrno=errno;emit(b);emit(newFlags);emit(newErrno);emit(session.validate());
  }
 }}
 if(std::fesetround(rounding)!=0)std::abort();
#if defined(__aarch64__)
 asm volatile("msr fpcr, %0"::"r"(saved));
#else
 (void)saved;
#endif
}
int main(int argc,char** argv){if(argc!=2)return 2;stream=std::fopen(argv[1],"wb");if(!stream)return 3;
 capture<rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>();
 capture<rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::neon>();
 capture<rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::portableFma>();
 capture<rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::neon>();
 return std::fclose(stream)==0?0:4;
}
