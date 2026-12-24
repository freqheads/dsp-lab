#include <dsp_lab/runtime_lti_variation_guard.hpp>
#include <cassert>
#include <cmath>
int main(){using namespace dsp_lab::runtime;
auto m=makeLtiSecondDifferenceModel({.25f,.5f,.25f},{1.f},1,1);VariationWindow<1,81>w;
for(int i=0;i<100;++i)w.push({.01});assert(m.allows(w.push({.01}),2.5e-4,2e-5));
for(int i=0;i<100;++i)w.push({i%2?1.:-1.});assert(!m.allows(w.push({1.}),2.5e-4,2e-5));
unsigned state=2404;int negatives=0;for(int i=0;i<8192;++i){VariationAccumulator<1>a;double x[3];for(auto&v:x){state=1664525*state+1013904223;v=(int(state>>16)-32768)/32768.;a.push({v});}const double actual=std::abs(.25*x[0]-.5*x[1]+.25*x[2]);assert(actual<=m.errorBound(a.value()));auto omitted=a.value();omitted.curvature=0;if(actual>m.errorBound(omitted))++negatives;}assert(negatives>8000);
auto dc=makeLtiSecondDifferenceModel({.5f},{1.f},1,0);assert(!dc.allows({.01,0,0,true},2.5e-4,2e-5));
w.reset();auto tiny=w.push({1e-12});assert(!m.allows(tiny,2.5e-4,2e-5));assert(m.allows(tiny,2.5e-4,2e-5,1e-6));assert(!m.allows(tiny,2.5e-4,2e-5,-1));
w.push({INFINITY});for(int i=0;i<80;++i)assert(!w.push({.01}).finite);assert(w.push({.01}).finite);
}
