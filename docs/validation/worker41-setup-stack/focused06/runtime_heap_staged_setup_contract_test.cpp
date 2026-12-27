// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include "allocation_test_attributes.hpp"
#include <array>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <pthread.h>
#if defined(__SSE__)
#include <xmmintrin.h>
#endif
namespace rt=dsp_lab::runtime;
namespace {
// Replacement allocation hooks require observable counters; optimized callers
// may otherwise cache ordinary globals across allocation-family expressions.
volatile bool tracking=false;
volatile std::size_t attempts=0,failAt=0,live=0;
std::size_t checks=0;
void* volatile owned[128]{};
void check(bool ok,const char* reason){++checks;if(!ok){tracking=false;std::fprintf(stderr,"FAIL %s\n",reason);std::exit(2);}}
void* allocate(std::size_t n,bool canThrow){
 if(tracking&&++attempts==failAt){if(canThrow)throw std::bad_alloc();return nullptr;}
 void* p=std::malloc(n?n:1);if(!p){if(canThrow)throw std::bad_alloc();return nullptr;}
 if(tracking){for(auto& slot:owned)if(!slot){slot=p;++live;return p;}std::abort();}return p;
}
void release(void* p)noexcept{for(auto& slot:owned)if(slot==p&&p){slot=nullptr;--live;break;}std::free(p);}
void begin(std::size_t failure=0){check(live==0,"prior tracked allocation survived");for(auto& slot:owned)slot=nullptr;attempts=0;failAt=failure;tracking=true;}
void end(){tracking=false;failAt=0;}
struct Fp{int rounding;std::uint64_t control;};
Fp fp(){Fp result{std::fegetround(),0};
#if defined(__aarch64__)
 __asm__ __volatile__("mrs %0, fpcr":"=r"(result.control));
#elif defined(__SSE__)
 result.control=_mm_getcsr()&~std::uint64_t(63);
#endif
 return result;
}
bool same(Fp a,Fp b){return a.rounding==b.rounding&&a.control==b.control;}
using Strict=rt::WindowedSincReader<double,64,1024>;
using Float=rt::FloatStoredSincReader<double,64,1024,256>;
using Delta=rt::PreparedFloatDeltaSincReader<double,64,1024,256>;
using Plan=rt::ChebyshevSincBasisPlan<9>;
using Cheb=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::neon>;
using Power=rt::CachedPower9History<rt::CachedPower9Evaluation::estrinFma,rt::CachedChebyshevBackend::neon>;
template<class R>bool heap(R& reader,double cutoff=1.,rt::SincPhaseInterpolation interpolation=rt::SincPhaseInterpolation::linear){return reader.prepareHeapStaged(cutoff,interpolation);}
bool heap(Delta& reader,double cutoff=1.,rt::SincPhaseInterpolation interpolation=rt::SincPhaseInterpolation::linear){return reader.prepareHeapStaged(cutoff,interpolation,rt::SincFloatDeltaPolicy::roundToNearestLifetime);}
template<class R>void readerContracts(std::size_t expected){
 for(bool prepared:{false,true})for(std::size_t failure=1;failure<=expected;++failure){
  auto reader=std::make_unique<R>();if(prepared)check(heap(*reader),"reader control setup");
  auto snapshot=std::make_unique<unsigned char[]>(sizeof(R));std::memcpy(snapshot.get(),reader.get(),sizeof(R));
  const auto before=fp();bool result=true,threw=false;begin(failure);
  try{result=heap(*reader,.63);}catch(...){threw=true;}end();
  check(!result&&!threw,"reader staging failure is false/noexcept");
  if(attempts!=failure||live!=0)std::fprintf(stderr,"reader_bytes=%zu prepared=%u fail_at=%zu attempts=%zu live=%zu\n",sizeof(R),unsigned(prepared),failure,attempts,live);
  check(attempts==failure&&live==0,"reader failure frees scratch");
  check(std::memcmp(snapshot.get(),reader.get(),sizeof(R))==0,"failed reader preserves complete original representation");
  check(same(before,fp()),"failed reader preserves FP controls");
 }
 auto reader=std::make_unique<R>();begin();const bool ready=heap(*reader);end();
 check(ready&&attempts==expected&&live==0,"successful reader scratch count/release");
 for(double invalid:{0.,-1.,1.01,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
  begin();const bool accepted=heap(*reader,invalid);end();check(!accepted&&attempts==0&&live==0,"invalid reader domain allocates nothing");
 }
 begin();const bool invalid=heap(*reader,1.,static_cast<rt::SincPhaseInterpolation>(99));end();check(!invalid&&attempts==0,"invalid interpolation allocates nothing");
 std::array<double,257> table{};table.fill(.25);begin();
 bool reads=true;for(unsigned i=0;i<128;++i){double value=-9.;reads=reads&&reader->readPeriodic(table.data(),table.size(),double(i)+.125,value);}
 end();check(reads&&attempts==0&&live==0,"reader processing remains allocation-free");
}
void planContracts(){
 auto reader=std::make_unique<Float>();check(heap(*reader),"plan reference setup");
 for(bool prepared:{false,true}){
  auto plan=std::make_unique<Plan>();if(prepared)check(plan->prepareHeapStaged(*reader),"plan control setup");
  const auto coefficients=plan->coefficients();const auto l1=plan->absoluteCoefficientSum();const bool wasReady=plan->ready();
  begin(1);const bool result=plan->prepareHeapStaged(*reader);end();
  check(!result&&attempts==1&&live==0,"plan staging failure false and freed");
  check(plan->ready()==wasReady&&plan->absoluteCoefficientSum()==l1&&plan->coefficients()==coefficients,"plan transaction");
 }
 Plan plan;begin();const bool ready=plan.prepareHeapStaged(*reader);end();check(ready&&attempts==1&&live==0,"plan scratch count");
 auto cold=std::make_unique<Float>();const auto coefficients=plan.coefficients();
 // Refused exports MAY incur one scratch attempt; the optimizer can elide an
 // unused allocation on a known-invalid reference. Valid-input failure-site
 // checks above retain their exact allocation attempt/cleanup requirements.
 begin();const bool bad=plan.prepareHeapStaged(*cold);end();
 check(!bad&&attempts<=1&&live==0&&plan.coefficients()==coefficients,"invalid reference export transaction");
 check(heap(*reader,1.,rt::SincPhaseInterpolation::nearest),"nearest control");
 begin();const bool nearest=plan.prepareHeapStaged(*reader);end();check(!nearest&&attempts<=1&&live==0&&plan.coefficients()==coefficients,"nearest reference transaction");
 Plan copy;begin(1);const bool copied=copy.prepareHeapStaged(plan);end();check(copied&&attempts==0&&copy.coefficients()==coefficients,"projected plan copy needs no scratch");
}
template<class C>void cacheContracts(bool projectionFirst){
 auto reader=std::make_unique<Float>();check(heap(*reader),"cache reference setup");
 typename C::History left,right;check(left.prepare(160,8.f)&&right.prepare(160,8.f),"cache history setup");
 typename C::Histories histories{&left,&right};auto cache=std::make_unique<C>();
 check(cache->prepareHeapStaged(histories,8.f,*reader),"cache control setup");
 for(unsigned i=0;i<340;++i){check(left.write(.125f)&&right.write(-.25f)&&cache->pushAfterWrite(histories),"fill cache");}
 const auto session=cache->beginReadSession(histories);check(session.validate(),"old session valid");
 typename C::Values reference{};check(cache->tryRead(histories,64.25,reference),"old stream readable");
 const auto intact=[&]{typename C::Values current{};check(session.validate()&&cache->tryRead(histories,64.25,current)&&std::memcmp(reference.data(),current.data(),sizeof(current))==0,"old cache/owner/session preserved");};
 begin(1);bool failed=cache->prepareHeapStaged(histories,8.f,*reader);end();check(!failed&&attempts==1&&live==0,"cache scratch failure false");intact();
 begin(2);bool threw=false;try{(void)cache->prepareHeapStaged(histories,8.f,*reader);}catch(const std::bad_alloc&){threw=true;}end();
 check(threw&&attempts==2&&live==0,"existing cache vector allocation still throws transactionally");intact();
 auto missing=histories;missing[1]=nullptr;begin();failed=cache->prepareHeapStaged(missing,8.f,*reader);end();
 check(!failed&&attempts==std::size_t(projectionFirst)&&live==0,"invalid cache metadata allocation order");intact();
 auto cold=std::make_unique<Float>();begin();failed=cache->prepareHeapStaged(histories,8.f,*cold);end();
 check(!failed&&attempts<=1&&live==0,"unprepared reference fails export");intact();
 auto projected=std::make_unique<Plan>();check(projected->prepareHeapStaged(*reader),"prepared reference plan");
 begin(1);threw=false;try{(void)cache->prepareHeapStaged(histories,8.f,*projected);}catch(const std::bad_alloc&){threw=true;}end();
 check(threw&&attempts==1&&live==0,"plan-copy cache storage keeps throwing contract");intact();
 auto wrong=histories;std::swap(wrong[0],wrong[1]);begin();failed=cache->reset(wrong);end();check(!failed&&attempts==0,"wrong owner reset refuses without allocation");intact();
 begin();bool reset=cache->reset(histories);bool processing=reset;
 for(unsigned i=0;i<180;++i){processing=processing&&left.write(.125f)&&right.write(-.25f)&&cache->pushAfterWrite(histories);}
 typename C::Values output{};processing=processing&&cache->tryRead(histories,64.25,output);end();
 check(processing&&attempts==0&&live==0&&!session.validate(),"reset/push/read allocate nothing and invalidate old session");
}
struct SmallState{
 std::unique_ptr<Strict> strict=std::make_unique<Strict>();
 std::unique_ptr<Float> reader=std::make_unique<Float>(),cold=std::make_unique<Float>();
 std::unique_ptr<Delta> delta=std::make_unique<Delta>();
 std::unique_ptr<Plan> plan=std::make_unique<Plan>();
 std::unique_ptr<Cheb> cheb=std::make_unique<Cheb>();
 std::unique_ptr<Power> power=std::make_unique<Power>();
 Cheb::History left,right;int result=0;std::size_t observedStack=0;
};
void* smallSetup(void* data)noexcept{
 auto& state=*static_cast<SmallState*>(data);
 try{
#if defined(__APPLE__)
  state.observedStack=pthread_get_stacksize_np(pthread_self());
#elif defined(__linux__)
  pthread_attr_t attr;if(pthread_getattr_np(pthread_self(),&attr)){state.result=1;return nullptr;}
  (void)pthread_attr_getstacksize(&attr,&state.observedStack);pthread_attr_destroy(&attr);
#endif
  if(std::fesetround(FE_TONEAREST)){state.result=2;return nullptr;}
  if(!state.left.prepare(160,8.f)||!state.right.prepare(160,8.f)){state.result=3;return nullptr;}
  const Cheb::Histories histories{&state.left,&state.right};
  for(unsigned repeat=0;repeat<2;++repeat){
   if(!heap(*state.strict)||!heap(*state.reader)||!heap(*state.delta)||
      !state.plan->prepareHeapStaged(*state.reader)||!state.plan->prepareHeapStaged(*state.strict)||
      !state.plan->prepareHeapStaged(*state.delta)||
      !state.cheb->prepareHeapStaged(histories,8.f,*state.reader)||
      !state.power->prepareHeapStaged(histories,8.f,*state.reader)){state.result=4;return nullptr;}
   if(state.plan->prepareHeapStaged(*state.cold)||heap(*state.reader,0.)||
      !state.cheb->reset(histories)||!state.power->reset(histories)){state.result=5;return nullptr;}
  }
 }catch(...){state.result=6;}
 return nullptr;
}
void smallStack(){
 auto state=std::make_unique<SmallState>();pthread_attr_t attributes;
 check(pthread_attr_init(&attributes)==0,"init controlled pthread attr");
 constexpr std::size_t requested=480*1024,observedCap=496*1024;
 check(pthread_attr_setstacksize(&attributes,requested)==0,"set controlled thread stack");
 std::size_t configured=0;check(pthread_attr_getstacksize(&attributes,&configured)==0&&configured==requested,"configured stack readback");
 pthread_t thread{};check(pthread_create(&thread,&attributes,smallSetup,state.get())==0,"create controlled setup-only thread");
 pthread_attr_destroy(&attributes);check(pthread_join(thread,nullptr)==0,"join setup-only thread");
 if(state->result!=0||!state->observedStack||state->observedStack>observedCap)
  std::fprintf(stderr,"small_setup result=%d requested_stack=%zu observed_stack=%zu observed_cap=%zu\n",state->result,requested,state->observedStack,observedCap);
 check(state->result==0&&state->observedStack>0&&state->observedStack<=observedCap,"heap setup and both cache paths fit controlled stack");
 std::printf("{\"pass\":true,\"requested_stack_bytes\":%zu,\"configured_stack_bytes\":%zu,\"observed_stack_bytes\":%zu,\"observed_stack_cap_bytes\":%zu,\"stack_reporting\":\"attribute configuration and native pthread report can differ; both recorded\",\"strict_float_delta_plan_cheb_power_setup\":true,\"sdk_executed\":false,\"performance_measured\":false}\n",requested,configured,state->observedStack,observedCap);
}
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){return allocate(n,true);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return allocate(n,true);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n,const std::nothrow_t&)noexcept{return allocate(n,false);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n,const std::nothrow_t&)noexcept{return allocate(n,false);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{release(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p)noexcept{release(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,std::size_t)noexcept{release(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,std::size_t)noexcept{release(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p,const std::nothrow_t&)noexcept{release(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p,const std::nothrow_t&)noexcept{release(p);}
int main(int argc,char** argv){
 check(std::fegetround()==FE_TONEAREST,"RNE setup caller");
 if(argc==2&&std::strcmp(argv[1],"--small-stack")==0){smallStack();return 0;}
 readerContracts<Strict>(1);readerContracts<Float>(2);readerContracts<Delta>(2);planContracts();
 auto delta=std::make_unique<Delta>();begin();const bool invalid=delta->prepareHeapStaged(1.,rt::SincPhaseInterpolation::linear,static_cast<rt::SincFloatDeltaPolicy>(99));end();check(!invalid&&attempts==0,"invalid delta policy attempts no allocation");
 cacheContracts<Cheb>(false);cacheContracts<Power>(true);check(live==0,"no tracked scratch leak");
 std::printf("{\"pass\":true,\"checks\":%zu,\"new_nothrow_sites_tested\":true,\"cache_storage_exception_tested\":true,\"processing_allocations\":0,\"performance_measured\":false}\n",checks);
}
