#pragma once
#include <dsp_lab/runtime_tanh_lut.hpp>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif
namespace dsp_lab::runtime {
// Private approximation: [0,10] Hermite table, explicit Float FMA Horner;
// odd extension, signed unit plateau >=10. Construct outside the audio callback.
template<unsigned Cells=512> class HermiteTanhBlock {
 static_assert(Cells>0 && Cells<=65536);
 std::array<std::array<float,4>,Cells> table_{};
public:
 HermiteTanhBlock() noexcept {
  for(unsigned i=0;i<Cells;++i){double x=double(i)*10/Cells,y=double(i+1)*10/Cells;
   double ad=std::tanh(x),bd=std::tanh(y);
   float a=float(ad),b=float(bd),c=float((1-ad*ad)*10/Cells),d=float((1-bd*bd)*10/Cells);
   table_[i]={a,c,-3.f*a+3.f*b-2.f*c-d,2.f*a-2.f*b+c+d};
  }
 }
 float operator()(float input) const noexcept {
  const float x=std::abs(input);if(!(x<10.f))return std::tanh(input);
  float pos=x*(float(Cells)/10.f);unsigned index=std::min(unsigned(pos),Cells-1);float t=pos-float(index);const auto& c=table_[index];
  return std::copysign(std::fma(t,std::fma(t,std::fma(t,c[3],c[2]),c[1]),c[0]),input);
 }
 void softClip(float* values,std::size_t count,float knee) const noexcept {
  knee=std::isfinite(knee)?std::clamp(knee,0.f,1.f):1.f;const float span=1.f-knee;std::size_t i=0;
#if defined(__aarch64__)
  if(span>0.f){const auto zero=vdupq_n_f32(0.f),one=vdupq_n_f32(1.f),k=vdupq_n_f32(knee),s=vdupq_n_f32(span);
   for(;i+4<=count;i+=4){auto input=vld1q_f32(values+i);input=vbslq_f32(vceqq_f32(input,input),input,zero);
    auto magnitude=vabsq_f32(input);auto signs=vandq_u32(vreinterpretq_u32_f32(input),vdupq_n_u32(0x80000000u));
    input=vbslq_f32(vcgtq_f32(magnitude,vdupq_n_f32(std::numeric_limits<float>::max())),vreinterpretq_f32_u32(vorrq_u32(signs,vdupq_n_u32(0x7f7fffffu))),input);
    magnitude=vabsq_f32(input);if(vmaxvq_f32(magnitude)<=knee){vst1q_f32(values+i,input);continue;}
    auto above=vdivq_f32(vsubq_f32(magnitude,k),s),a=vminq_f32(vmaxq_f32(above,zero),vdupq_n_f32(10.f));
    auto pos=vmulq_n_f32(a,float(Cells)/10.f);auto idx=vminq_u32(vcvtq_u32_f32(pos),vdupq_n_u32(Cells-1));auto t=vsubq_f32(pos,vcvtq_f32_u32(idx));
    unsigned indices[4];vst1q_u32(indices,idx);
    auto r0=vld1q_f32(table_[indices[0]].data()),r1=vld1q_f32(table_[indices[1]].data()),r2=vld1q_f32(table_[indices[2]].data()),r3=vld1q_f32(table_[indices[3]].data());
    auto x01=vtrnq_f32(r0,r1),x23=vtrnq_f32(r2,r3);
    auto c0=vcombine_f32(vget_low_f32(x01.val[0]),vget_low_f32(x23.val[0]));
    auto c1=vcombine_f32(vget_low_f32(x01.val[1]),vget_low_f32(x23.val[1]));
    auto c2=vcombine_f32(vget_high_f32(x01.val[0]),vget_high_f32(x23.val[0]));
    auto c3=vcombine_f32(vget_high_f32(x01.val[1]),vget_high_f32(x23.val[1]));
    auto tanh=vfmaq_f32(c0,t,vfmaq_f32(c1,t,vfmaq_f32(c2,t,c3)));tanh=vbslq_f32(vcgeq_f32(above,vdupq_n_f32(10.f)),one,tanh);
    auto mag=vfmaq_f32(k,tanh,s);auto output=vreinterpretq_f32_u32(vorrq_u32(signs,vreinterpretq_u32_f32(mag)));
    output=vbslq_f32(vcltq_f32(magnitude,k),input,output);vst1q_f32(values+i,output);
   }
  }
#endif
  for(;i<count;++i)values[i]=softClipWithTanh(values[i],knee,*this);
 }
};
}
