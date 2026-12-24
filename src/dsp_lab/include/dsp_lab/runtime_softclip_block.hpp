#pragma once
#include <dsp_lab/runtime_tanh_reduced.hpp>
#include <dsp_lab/runtime_tanh_lut.hpp>
#include <cstddef>
#include <limits>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif
namespace dsp_lab::runtime {
// Private experimental constant-knee block; explicit Float FMA policy.
template<bool UniformRegions=false> inline void softClipReducedBlockPolicy(float* values,std::size_t count,float knee) noexcept {
 knee=std::isfinite(knee)?std::clamp(knee,0.f,1.f):1.f;
 const float span=1.f-knee;
 std::size_t i=0;
#if defined(__aarch64__)
 if(span>0.f){
  const auto one=vdupq_n_f32(1.f),zero=vdupq_n_f32(0.f),k=vdupq_n_f32(knee),s=vdupq_n_f32(span);
  float saturationInput=0.f,saturationMagnitude=0.f;
  if constexpr(UniformRegions){saturationInput=std::fma(16.f,span,knee);saturationMagnitude=std::fma(1.f,span,knee);}
  for(;i+4<=count;i+=4){
   auto input=vld1q_f32(values+i);
   input=vbslq_f32(vceqq_f32(input,input),input,zero);
   auto abs=vabsq_f32(input);
   input=vbslq_f32(vcgtq_f32(abs,vdupq_n_f32(std::numeric_limits<float>::max())),
      vreinterpretq_f32_u32(vorrq_u32(vandq_u32(vreinterpretq_u32_f32(input),vdupq_n_u32(0x80000000u)),vdupq_n_u32(0x7f7fffffu))),input);
   abs=vabsq_f32(input);
   if constexpr(UniformRegions){
    if(vmaxvq_f32(abs)<=knee){vst1q_f32(values+i,input);continue;}
    if(vminvq_f32(abs)>=saturationInput){
     auto out=vreinterpretq_f32_u32(vorrq_u32(vandq_u32(vreinterpretq_u32_f32(input),vdupq_n_u32(0x80000000u)),vreinterpretq_u32_f32(vdupq_n_f32(saturationMagnitude))));
     vst1q_f32(values+i,out);continue;
    }
   }
   auto a=vdivq_f32(vsubq_f32(abs,k),s);
   // Clamp only evaluator work; retain original eligibility and tiny masks.
   auto q=vmulq_n_f32(vminq_f32(vmaxq_f32(a,zero),vdupq_n_f32(10.f)),.25f),z=vmulq_f32(q,q);
   auto n=vfmaq_f32(vdupq_n_f32(135135.f),z,vfmaq_f32(vdupq_n_f32(17325.f),z,vaddq_f32(vdupq_n_f32(378.f),z)));
   auto d=vfmaq_f32(vdupq_n_f32(135135.f),z,vfmaq_f32(vdupq_n_f32(62370.f),z,vfmaq_f32(vdupq_n_f32(3150.f),vdupq_n_f32(28.f),z)));
   auto t=vdivq_f32(vmulq_f32(q,n),d);
   t=vdivq_f32(vaddq_f32(t,t),vfmaq_f32(one,t,t));
   t=vdivq_f32(vaddq_f32(t,t),vfmaq_f32(one,t,t));
   t=vbslq_f32(vcltq_f32(a,vdupq_n_f32(0x1p-12f)),a,t);
   t=vbslq_f32(vcgeq_f32(a,vdupq_n_f32(10.f)),one,t);
   auto mag=vfmaq_f32(k,t,s);
   auto out=vreinterpretq_f32_u32(vorrq_u32(vandq_u32(vreinterpretq_u32_f32(input),vdupq_n_u32(0x80000000u)),vreinterpretq_u32_f32(mag)));
   out=vbslq_f32(vcltq_f32(abs,k),input,out);
   vst1q_f32(values+i,out);
  }
 }
#endif
 for(;i<count;++i) values[i]=softClipWithTanh(values[i],knee,tanhReducedFloat);
}
inline void softClipReducedBlock(float* values,std::size_t count,float knee) noexcept {
 softClipReducedBlockPolicy<false>(values,count,knee);
}
}
