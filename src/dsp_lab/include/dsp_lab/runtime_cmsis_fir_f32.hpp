#pragma once
// Optional dependency: compile/link CMSIS-DSP's f32 FIR + decimator kernels
// and initialization functions with the SAME ARM_MATH_NEON definition as here.
#include "runtime_fir_f32.hpp"
#include <dsp/filtering_functions.h>
#include <cstring>
#include <memory>
#include <mutex>

namespace dsp_lab { namespace runtime {
// Owns coefficient/state storage. API matches FirF32, including phase-0 stride.
// CMSIS expects reversed coefficients and accumulates in a different order;
// this backend does NOT promise bitwise equivalence to FirF32.
class CmsisFirF32 {
    // Exact interning is configure-time only. Pointer identity is collision-free
    // while a plan remains alive; weak slots never keep stale plans alive.
    struct SignalPlan {std::vector<float> coefficients;std::size_t maximum,stateSize;unsigned stride;};
    std::shared_ptr<const SignalPlan> plan_;
    static std::shared_ptr<const SignalPlan> intern(const std::vector<float>& c,std::size_t m,unsigned stride,std::size_t extent){
        static std::mutex mutex;static std::vector<std::weak_ptr<const SignalPlan>> plans;
        const std::lock_guard<std::mutex> lock(mutex);
        for(auto i=plans.begin();i!=plans.end();){
            auto p=i->lock();if(!p){i=plans.erase(i);continue;}
            if(p->maximum==m&&p->stride==stride&&p->stateSize==extent&&p->coefficients.size()==c.size()&&
               std::memcmp(p->coefficients.data(),c.data(),c.size()*sizeof(float))==0)return p;
            ++i;
        }
        auto p=std::make_shared<const SignalPlan>(SignalPlan{c,m,extent,stride});plans.push_back(p);return p;
    }
    std::vector<float> reversed_,state_;
    arm_fir_instance_f32 fir_{};
    arm_fir_decimate_instance_f32 decimator_{};
    std::size_t maximum_=0;
    unsigned stride_=1;
public:
    CmsisFirF32()=default;
    CmsisFirF32(const CmsisFirF32&)=delete;
    CmsisFirF32& operator=(const CmsisFirF32&)=delete;
    CmsisFirF32(CmsisFirF32&&)=default;
    CmsisFirF32& operator=(CmsisFirF32&&)=default;
    void configure(const std::vector<float>& coeffs,std::size_t maximum,unsigned stride=1) {
        plan_.reset(); // Failed reconfiguration must never retain an old permit.
        const auto extent=fir32_detail::stateSize(coeffs.size(),maximum,stride);
        reversed_.assign(coeffs.rbegin(),coeffs.rend());reversed_.resize(coeffs.size()+4,0.f);state_.assign(extent+8,0.f);
        maximum_=maximum;stride_=stride;
        if(stride==1)arm_fir_init_f32(&fir_,uint16_t(coeffs.size()),reversed_.data(),state_.data(),uint32_t(maximum));
        else if(arm_fir_decimate_init_f32(&decimator_,uint16_t(coeffs.size()),uint8_t(stride),reversed_.data(),state_.data(),uint32_t(maximum))!=ARM_MATH_SUCCESS)
            throw std::invalid_argument("CMSIS decimator rejected dimensions");
        plan_=intern(reversed_,maximum_,stride_,state_.size());
    }
    void reserve(std::size_t maximum) {
        if(maximum<=maximum_)return;
        plan_.reset();
        const auto extent=fir32_detail::stateSize(reversed_.size(),maximum,stride_);
        state_.resize(extent+8,0.f);maximum_=maximum;
        if(stride_==1)fir_.pState=state_.data();else decimator_.pState=state_.data();
        plan_=intern(reversed_,maximum_,stride_,state_.size());
    }
    bool signalPlanCompatibleWith(const CmsisFirF32& other) const noexcept {
        return plan_ && plan_.get()==other.plan_.get();
    }
    bool copySignalHistoryFrom(const CmsisFirF32& other) noexcept {
#if defined(ARM_MATH_MVEF)
        return copySignalStateFrom(other); // MVE prefix layout is not qualified.
#else
        if(!signalPlanCompatibleWith(other))return false;
        if(this==&other)return true;
        const auto taps=stride_==1?fir_.numTaps:decimator_.numTaps;
        if(!taps)return false;
        std::copy_n(other.state_.data(),std::size_t(taps-1),state_.data());
        return true;
#endif
    }
    bool copySignalStateFrom(const CmsisFirF32& other) noexcept {
        if(!plan_ || plan_.get()!=other.plan_.get())return false;
        std::copy(other.state_.begin(),other.state_.end(),state_.begin());return true;
    }
    void reset() noexcept {std::fill(state_.begin(),state_.end(),0.);}
    std::size_t storageBytes() const noexcept {return (reversed_.capacity()+state_.capacity())*sizeof(float);}
    bool process(const float* input,float* output,std::size_t count) noexcept {
        if(reversed_.empty() || count>maximum_ || count%stride_)return false;
        if(!count)return true;
        if(!input || !output)return false;
        if(stride_==1)arm_fir_f32(&fir_,input,output,uint32_t(count));
        else arm_fir_decimate_f32(&decimator_,input,output,uint32_t(count));
        return true;
    }
};
}} // namespace dsp_lab::runtime
