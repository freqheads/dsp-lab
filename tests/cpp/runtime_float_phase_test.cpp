#include "allocation_test_attributes.hpp"
// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cfenv>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <vector>
using namespace dsp_lab::runtime;
static std::size_t checks=0,allocations=0,exact=0,transactions=0;
static double maxLegacyDifference=0.,maxCancellationDifference=0.;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){++allocations;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void*p)noexcept{std::free(p);}
static void require(bool b,const char*m){++checks;if(!b){std::fprintf(stderr,"FAIL %s\n",m);std::exit(2);}}
static bool same(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
constexpr auto F=SincMixedPrecision::float32Fma;
constexpr auto V=SincMixedBackend::neon4,S=SincMixedBackend::portableFma;
template<std::size_t P,SincMixedBackend B>void test(){
 using Small=FloatStoredSincReader<double,64,1024,P>;
 using Nested=FloatStoredSincReader<double,64,P>;
 auto small=std::make_unique<Small>();auto nested=std::make_unique<Nested>();
 auto legacy=std::make_unique<WindowedSincReader<double,64,1024>>();
 for(double cutoff:{1.,.63,.01}){
  require(small->prepare(cutoff,SincPhaseInterpolation::linear)&&nested->prepare(cutoff,SincPhaseInterpolation::linear)&&legacy->prepare(cutoff,SincPhaseInterpolation::linear),"linear prepare");
  // Independent small legacy design computes the same exact nested fractions.
  // Positive ordinary float inputs keep this away from cancellation/zero fallback.
  std::vector<float>table(257);for(std::size_t k=0;k<table.size();++k)table[k]=float(.25+.1*std::sin(double(k)*.113));
  for(std::size_t p=0;p<=P;++p){
   const double edge=double(p)/double(P);
   for(double fraction:{std::nextafter(edge,0.),edge,std::nextafter(edge,1.),edge+.5/double(P)}){
    double a=91.,b=91.;auto before=allocations;
    require(small->template readPeriodicWithPolicy<F,B>(table.data(),table.size(),40.+fraction,a),"small periodic edge");
    require(nested->template readPeriodicWithPolicy<F,B>(table.data(),table.size(),40.+fraction,b),"nested periodic edge");
    require(before==allocations,"periodic edge noalloc");require(same(a,b),"exact nested row/coordinate reference");++exact;
    std::vector<double>promoted(table.begin(),table.end());double old=0.;require(legacy->readPeriodic(promoted.data(),promoted.size(),40.+fraction,old),"legacy ordinary");
    maxLegacyDifference=std::max(maxLegacyDifference,std::abs(old-a));
   }
  }
  // Same-coordinate positive rings with every wrap seam and phase endpoints.
  for(std::size_t cap:{66u,67u,95u,128u,129u,257u}){
   DelayLine<float>h(0.f);h.prepare(cap);
   for(std::size_t k=0;k<cap;++k)h.write(float(.25+.1*std::sin(double(k)*.117)));
   for(std::size_t cursor=0;cursor<cap;++cursor){h.write(float(.25+.1*std::sin(double(cursor)*.173)));
    for(double fraction:{0.,std::nextafter(0.,1.),1./double(P),.5,std::nextafter(1.,0.)}){
     const double age=std::min(32.+fraction,std::nextafter(33.,32.));
     double a=91.,b=91.;auto before=allocations;
     require(small->template readHistoryWithPolicy<F,B>(h,cap,age,a),"small history edge");
     require(nested->template readHistoryWithPolicy<F,B>(h,cap,age,b),"nested history edge");
     require(before==allocations,"history edge noalloc");require(same(a,b),"exact nested history");++exact;
    }
   }
  }
  // Invalid preparation keeps old coefficient/interpolation configuration.
  double before=0.,after=0.;require(small->template readPeriodicWithPolicy<F,B>(table.data(),257,40.125,before),"pre transaction");
  for(double invalid:{0.,-1.,1.01,std::numeric_limits<double>::quiet_NaN()})require(!small->prepare(invalid,SincPhaseInterpolation::linear),"reject invalid cutoff");
  require(!small->prepare(.5,static_cast<SincPhaseInterpolation>(99)),"reject invalid interpolation");
  require(small->template readPeriodicWithPolicy<F,B>(table.data(),257,40.125,after)&&same(before,after),"prepare preserves old state");++transactions;
  // Nearest is complete original1024 fallback including the last nearest row.
  require(small->prepare(cutoff,SincPhaseInterpolation::nearest)&&legacy->prepare(cutoff,SincPhaseInterpolation::nearest),"nearest prepare");
  std::vector<double>promoted(table.begin(),table.end());
  for(std::size_t p=0;p<=1024;++p)for(double delta:{-.5/1024.,0.,.5/1024.}){
   const double position=40.+double(p)/1024.+delta;double a=91.,b=91.;
   require(small->template readPeriodicWithPolicy<F,B>(table.data(),257,position,a),"nearest typed");
   require(legacy->readPeriodic(promoted.data(),257,position,b),"nearest legacy");require(same(a,b),"nearest exact full-bank fallback");++exact;
  }
 }
 require(small->prepare(1.,SincPhaseInterpolation::linear)&&legacy->prepare(1.,SincPhaseInterpolation::linear),"final prepare");
 for(float special:{0.f,-0.f,std::numeric_limits<float>::denorm_min(),std::numeric_limits<float>::max(),std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()}){
  for(std::size_t tap=0;tap<64;++tap){
   std::vector<float>table(64,.25f);table[tap]=special;std::vector<double>promoted(table.begin(),table.end());
   double a=91.,b=91.;auto before=allocations;
   bool ar=small->template readPeriodicWithPolicy<F,B>(table.data(),64,.123,a);bool br=legacy->readPeriodic(promoted.data(),64,.123,b);
   require(before==allocations,"fallback noalloc");require(ar==br&&same(a,b),"unsafe exact1024 fallback/transaction");++transactions;
  }
 }
 // Cancellation witnesses remain unfitted and finite, and both signed zeros
 // take complete legacy fallback. Symmetric cancellation can be nonzero due to
 // the declared float arithmetic; record the raw delta rather than relative error.
 for(bool zero:{false,true}){
  std::array<float,2>table{zero?0.f:.25f,zero?-0.f:-.25f};std::array<double,2>promoted{double(table[0]),double(table[1])};
  for(double position:{0.,.5,std::nextafter(.5,0.),std::nextafter(.5,1.),std::nextafter(1.,0.)}){
   double a=91.,b=91.;require(small->template readPeriodicWithPolicy<F,B>(table.data(),2,position,a),"cancellation finite");
   require(legacy->readPeriodic(promoted.data(),2,position,b),"cancellation legacy");require(std::isfinite(a),"cancellation numerical stability");
   if(zero)require(same(a,b),"zero cancellation exact fallback");
   maxCancellationDifference=std::max(maxCancellationDifference,std::abs(a-b));
  }
 }
 std::printf("{\"prepared_phases\":%zu,\"reader_bytes\":%zu,\"float_coefficient_bytes\":%zu,\"full_fallback_phases\":1024,\"backend\":%d}\n",P,sizeof(Small),Small::coefficientBytes,int(B));
}
int main(){require(std::fegetround()==FE_TONEAREST,"RNE");test<256,S>();test<256,V>();
 std::printf("{\"status\":\"passed\",\"checks\":%zu,\"exact_comparisons\":%zu,\"transactions\":%zu,\"max_raw_legacy_difference\":%.17g,\"max_cancellation_difference\":%.17g,\"timing\":false}\n",checks,exact,transactions,maxLegacyDifference,maxCancellationDifference);
}

DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
