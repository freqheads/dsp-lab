#pragma once
#include <dsp_lab/runtime_monotonic_window.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>
namespace dsp_lab::runtime {
struct VariationSummary {double peak=0,slope=0,curvature=0;bool finite=true;};
template<std::size_t Channels> class VariationAccumulator {
 static_assert(Channels>0);
 std::array<double,Channels> previous{},older{};std::size_t seen=0;VariationSummary summary;
public:
 void reset(){previous={};older={};seen=0;summary={};}
 void push(const std::array<double,Channels>& frame){
  for(double x:frame)if(!std::isfinite(x)){summary.finite=false;return;}
  for(std::size_t c=0;c<Channels;++c){const double x=frame[c];summary.peak=std::max(summary.peak,std::abs(x));
   if(seen)summary.slope=std::max(summary.slope,std::abs(x-previous[c]));
   if(seen>1)summary.curvature=std::max(summary.curvature,std::abs(x-2*previous[c]+older[c]));
   older[c]=previous[c];previous[c]=x;
  }++seen;
 }
 const VariationSummary& value()const{return summary;}
};
template<std::size_t Channels,std::size_t Window> class VariationWindow {
 static_assert(Channels>0&&Window>0);
 std::array<double,Channels> previous{},older{};
 MonotonicWindow<double,Window> magnitudes,slopes,curvatures;std::size_t invalid=0;
public:
 void reset(){previous={};older={};magnitudes.reset();slopes.reset();curvatures.reset();invalid=0;}
 VariationSummary push(const std::array<double,Channels>& frame){
  for(double x:frame)if(!std::isfinite(x)){reset();invalid=Window;return {0,0,0,false};}
  double peak=0,slope=0,curvature=0;
  for(std::size_t c=0;c<Channels;++c){const double x=frame[c];peak=std::max(peak,std::abs(x));slope=std::max(slope,std::abs(x-previous[c]));curvature=std::max(curvature,std::abs(x-2*previous[c]+older[c]));older[c]=previous[c];previous[c]=x;}
  if(invalid)--invalid;
  return {magnitudes.push(peak),slopes.push(slope),curvatures.push(curvature),invalid==0};
 }
};
struct LtiSecondDifferenceModel {
 double mass=0,firstMoment=0,curvatureL1=0,roundingRelative=0;
 double errorBound(const VariationSummary& s)const {
  return (mass+roundingRelative)*s.peak+firstMoment*s.slope+curvatureL1*s.curvature;
 }
 bool allows(const VariationSummary& s,double relativeBudget,double absoluteBudget,double referenceFloor=0)const {
  if(!s.finite||!std::isfinite(s.peak)||!std::isfinite(s.slope)||!std::isfinite(s.curvature)||s.peak<0||s.slope<0||s.curvature<0||!std::isfinite(relativeBudget)||!std::isfinite(absoluteBudget)||relativeBudget<0||absoluteBudget<0||!std::isfinite(referenceFloor)||referenceFloor<0)return false;
  const double bound=errorBound(s);return std::isfinite(bound)&&bound<=absoluteBudget&&bound<=relativeBudget*std::max(s.peak,referenceFloor);
 }
};
inline LtiSecondDifferenceModel makeLtiSecondDifferenceModel(const std::vector<float>& up,const std::vector<float>& down,unsigned factor,std::size_t nativeDelay){
 if(up.empty()||down.empty()||!factor)throw std::invalid_argument("Nonempty FIR coefficients and positive phase stride required");
 for(float v:up)if(!std::isfinite(v))throw std::invalid_argument("Finite FIR coefficients required");
 for(float v:down)if(!std::isfinite(v))throw std::invalid_argument("Finite FIR coefficients required");
 std::vector<double> response((up.size()+down.size()-2)/factor+1,0.);
 if(nativeDelay>=response.size())throw std::invalid_argument("Native delay outside response support");
 for(std::size_t i=0;i<up.size();++i)for(std::size_t j=0;j<down.size();++j)if((i+j)%factor==0)response[(i+j)/factor]+=double(up[i])*double(down[j]);
 response[nativeDelay]-=1.;LtiSecondDifferenceModel m;
 double mass=0,moment=0;for(std::size_t k=0;k<response.size();++k){mass+=response[k];moment+=double(k)*response[k];}
 m.mass=std::abs(mass);m.firstMoment=std::abs(moment);
 for(std::size_t j=2;j<response.size();++j){double term=0;for(std::size_t k=j;k<response.size();++k)term+=response[k]*double(k-j+1);m.curvatureL1+=std::abs(term);}
 double upL1=0,downL1=0;for(unsigned phase=0;phase<factor;++phase){double sum=0;for(std::size_t i=phase;i<up.size();i+=factor)sum+=std::abs(double(up[i]));upL1=std::max(upL1,sum);}for(float v:down)downL1+=std::abs(double(v));
 const double unit=0x1p-24;const auto count=(up.size()+factor-1)/factor;
 const double gu=(count+1)*unit/(1-(count+1)*unit),gd=(down.size()+1)*unit/(1-(down.size()+1)*unit);
 if(gu<0||gd<0||!std::isfinite(gu)||!std::isfinite(gd))throw std::invalid_argument("FIR length exceeds rounding model");
 // Dot-product triangle allowance plus extra cast/post-operation margin.
 // This model is not a directed-rounding proof of an arbitrary vendor backend.
 m.roundingRelative=(gu+gd+gu*gd)*upL1*downL1+16*unit*(upL1*downL1+1);
 return m;
}
}
