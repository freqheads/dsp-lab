#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <dsp_lab/runtime_dynamics.hpp>
namespace dsp_lab::runtime {
// Hermite interpolation of tanh on [0,10]; odd extension. No allocation.
// Construct outside processing; nonfinite and outside-domain inputs use std::tanh.
template<unsigned N=512,bool SaturateFloatPlateau=false> class CubicTanhLut {
    static_assert(N>0); std::array<float,N+1> value{},slope{};
public:
    CubicTanhLut() noexcept { for(unsigned i=0;i<=N;++i){double t=std::tanh(double(i)*10./N);value[i]=float(t);slope[i]=float((1.-t*t)*10./N);} }
    float operator()(float input) const noexcept {
        float x=std::abs(input);if constexpr(SaturateFloatPlateau){if(x>=10.f)return std::copysign(1.f,input);}
        if(!(x<10.f))return std::tanh(input);
        float pos=x*(float(N)/10.f);unsigned i=std::min(unsigned(pos),N-1);float t=pos-float(i);
        float a=value[i], b=value[i+1],c=slope[i],d=slope[i+1];
        float y=((2.f*a-2.f*b+c+d)*t+(-3.f*a+3.f*b-2.f*c-d))*t*t+c*t+a;
        return std::copysign(y,input);
    }
};
template<class Tanh> inline float softClipWithTanh(float input,float knee,const Tanh& tanh) noexcept {
    input=finiteSaturate(input);knee=std::isfinite(knee)?std::clamp(knee,0.f,1.f):1.f;
    if(std::abs(input)<knee)return input;float span=1.f-knee;
    if(!(span>0.f))return std::clamp(input,-1.f,1.f);
    float above=(std::abs(input)-knee)/span;
    return std::copysign(std::fma(tanh(above),span,knee),input);
}
}
