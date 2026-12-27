// SPDX-License-Identifier: MIT
// Complete deterministic statuses/value bits; setup allocation is not output.
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include <array>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <limits>
#ifndef DSP_LAB_TEST_HEAP_SETUP
#define DSP_LAB_TEST_HEAP_SETUP 0
#endif
namespace rt=dsp_lab::runtime;
namespace {
void require(bool value){if(!value){std::fputs("setup trace precondition failed\n",stderr);std::exit(2);}}
template<class T>void emit(const T& value){require(std::fwrite(&value,sizeof(value),1,stdout)==1);}
void status(bool value){emit(std::uint8_t(value));}
void result(bool ok,double value){status(ok);emit(value);emit(std::int32_t(std::fetestexcept(FE_ALL_EXCEPT)));}
template<class R>bool prepare(R& r,double cutoff,rt::SincPhaseInterpolation policy){
#if DSP_LAB_TEST_HEAP_SETUP
 return r.prepareHeapStaged(cutoff,policy);
#else
 return r.prepare(cutoff,policy);
#endif
}
template<std::size_t P>bool prepare(rt::PreparedFloatDeltaSincReader<double,64,1024,P>& r,double cutoff,rt::SincPhaseInterpolation policy){
#if DSP_LAB_TEST_HEAP_SETUP
 return r.prepareHeapStaged(cutoff,policy,rt::SincFloatDeltaPolicy::roundToNearestLifetime);
#else
 return r.prepare(cutoff,policy,rt::SincFloatDeltaPolicy::roundToNearestLifetime);
#endif
}
template<class P,class R>bool project(P& p,const R& r){
#if DSP_LAB_TEST_HEAP_SETUP
 return p.prepareHeapStaged(r);
#else
 return p.prepare(r);
#endif
}
template<class C,class R>bool cachePrepare(C& c,const typename C::Histories& h,const R& r){
#if DSP_LAB_TEST_HEAP_SETUP
 return c.prepareHeapStaged(h,8.f,r);
#else
 return c.prepare(h,8.f,r);
#endif
}
using Strict=rt::WindowedSincReader<double,64,1024>;
using Float=rt::FloatStoredSincReader<double,64,1024,256>;
using Delta=rt::PreparedFloatDeltaSincReader<double,64,1024,256>;
using Plan=rt::ChebyshevSincBasisPlan<9,64,1024,1024>;
using Bank=std::array<double,1025*64>;
using Pair=std::array<double,2>;
constexpr auto precision=rt::SincMixedPrecision::float32Fma;
template<class R>void commonReader(R& reader){
 emit(std::uint64_t(sizeof(R)));emit(std::uint64_t(alignof(R)));
 auto bank=std::make_unique<Bank>();
 std::array<double,257> table{};rt::DelayLine<double> history(0.);history.prepare(257);
 for(std::size_t i=0;i<table.size();++i){table[i]=double(int((i*73)%127)-63)/128.;history.write(table[i]);}
 bank->fill(-17.25);status(reader.exportLinearCoefficientBank(*bank));for(double v:*bank)emit(v);
 for(auto policy:{rt::SincPhaseInterpolation::linear,rt::SincPhaseInterpolation::nearest})
 for(double cutoff:{1.,.63,.125}){
  status(prepare(reader,cutoff,policy));bank->fill(-17.25);
  status(reader.exportLinearCoefficientBank(*bank));for(double v:*bank)emit(v);
  for(std::size_t phase=0;phase<1024;++phase){
   const double fraction=(double(phase)+.371)/1024.;double value=-173.25;
   std::feclearexcept(FE_ALL_EXCEPT);const bool ok=reader.readPeriodic(table.data(),table.size(),-31.+fraction,value);result(ok,value);
   value=-173.25;std::feclearexcept(FE_ALL_EXCEPT);const bool past=reader.readHistory(history,257,40.+fraction,value);result(past,value);
  }
  for(double invalid:{0.,-1.,1.01,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})status(prepare(reader,invalid,policy));
  status(prepare(reader,1.,static_cast<rt::SincPhaseInterpolation>(99)));
  bank->fill(-17.25);status(reader.exportLinearCoefficientBank(*bank));for(double v:*bank)emit(v);
 }
 auto copy=std::make_unique<R>(reader);bank->fill(-17.25);status(copy->exportLinearCoefficientBank(*bank));for(double v:*bank)emit(v);
}
template<class R>void mixedReader(R& reader){
 commonReader(reader);
 std::array<float,257> table{};rt::DelayLine<float> history(0.f);history.prepare(257);
 for(auto policy:{rt::SincPhaseInterpolation::linear,rt::SincPhaseInterpolation::nearest}){
  status(prepare(reader,1.,policy));
  for(unsigned kind=0;kind<7;++kind){
   history.reset();
   for(std::size_t i=0;i<table.size();++i){
    float v=float(int((i*73)%127)-63)/128.f;
    if(kind==1)v=0.f;else if(kind==2)v=0x1p-120f;else if(kind==3)v=i%2?8.f:-8.f;
    else if(kind==4)v=std::numeric_limits<float>::max();
    else if(kind==5)v=std::numeric_limits<float>::infinity();
    else if(kind==6)v=std::numeric_limits<float>::quiet_NaN();
    table[i]=v;history.write(v);
   }
   for(double position:{-10000.25,-.125,0.,.125,32.5,256.75,1e8}){
    double value=-173.25;std::feclearexcept(FE_ALL_EXCEPT);
    const bool ok=reader.template readPeriodicWithPolicy<precision,rt::SincMixedBackend::portableFma>(table.data(),table.size(),position,value);result(ok,value);
    value=-173.25;std::feclearexcept(FE_ALL_EXCEPT);
    const bool native=reader.template readPeriodicWithPolicy<precision,rt::SincMixedBackend::neon4>(table.data(),table.size(),position,value);result(native,value);
   }
   for(double age:{-1.,0.,31.999,32.,32.125,40.5,222.999,223.}){
    double value=-173.25;std::feclearexcept(FE_ALL_EXCEPT);
    const bool ok=reader.template readHistoryWithPolicy<precision,rt::SincMixedBackend::neon4>(history,257,age,value);result(ok,value);
   }
  }
 }
}
template<class C>void cacheTrace(Float& reader){
 emit(std::uint64_t(sizeof(C)));emit(std::uint64_t(alignof(C)));
 auto cache=std::make_unique<C>();typename C::History left,right;
 require(left.prepare(160,8.f)&&right.prepare(160,8.f));typename C::Histories h{&left,&right};
 status(cachePrepare(*cache,h,reader));
 for(unsigned kind=0;kind<4;++kind){
  status(left.reset());status(right.reset());status(cache->reset(h));
  for(unsigned i=0;i<340;++i){
   const float a=kind==0?float(int(i%31)-15)/32.f:kind==1?0.f:kind==2?0x1p-120f:(i%2?8.f:-8.f);
   status(left.write(a));status(right.write(-a));status(cache->pushAfterWrite(h));
  }
  const auto session=cache->beginReadSession(h);status(session.validate());
  for(double age:{-1.,31.999,32.,32.125,40.5,64.75,126.999,127.}){
   Pair direct{-173.25,91.5},tentative=direct;std::feclearexcept(FE_ALL_EXCEPT);
   status(cache->tryRead(h,age,direct));emit(direct[0]);emit(direct[1]);emit(std::int32_t(std::fetestexcept(FE_ALL_EXCEPT)));
   status(session.tryReadTentative(age,tentative));emit(tentative[0]);emit(tentative[1]);status(session.validate());
  }
  auto wrong=h;std::swap(wrong[0],wrong[1]);status(cache->reset(wrong));status(session.validate());
  status(left.write(.25f));status(right.write(-.125f));status(session.validate());status(cache->pushAfterWrite(h));status(session.validate());
  status(cachePrepare(*cache,h,reader));status(session.validate());
 }
}
}
int main(){
 require(std::fegetround()==FE_TONEAREST);
 auto strict=std::make_unique<Strict>();commonReader(*strict);
 auto reader=std::make_unique<Float>();mixedReader(*reader);
 auto delta=std::make_unique<Delta>();mixedReader(*delta);status(delta->preparedFloatDeltasReady());
 require(prepare(*reader,1.,rt::SincPhaseInterpolation::linear));
 auto plan=std::make_unique<Plan>();status(project(*plan,*reader));status(plan->ready());
 for(const auto& row:plan->coefficients())for(double value:row)emit(value);emit(plan->absoluteCoefficientSum());
 Float cold;status(project(*plan,cold));status(plan->ready());
 for(const auto& row:plan->coefficients())for(double value:row)emit(value);emit(plan->absoluteCoefficientSum());
 auto copy=std::make_unique<Plan>();status(project(*copy,*plan));
 for(const auto& row:copy->coefficients())for(double value:row)emit(value);
 cacheTrace<rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>>(*reader);
 cacheTrace<rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::neon>>(*reader);
 cacheTrace<rt::CachedPower9History<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::neon>>(*reader);
 cacheTrace<rt::CachedPower9History<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma>>(*reader);
 require(std::fegetround()==FE_TONEAREST);require(!std::ferror(stdout));
}
