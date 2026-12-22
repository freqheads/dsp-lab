#pragma once
// Optional dependency: compile/link CMSIS-DSP's f64 FIR + decimator kernels
// and initialization functions with the SAME ARM_MATH_NEON definition as here.
#include "runtime_fir.hpp"
#include <dsp/filtering_functions.h>

namespace dsp_lab { namespace runtime {
// Owns coefficient/state storage. API matches FirF64, including phase-0 stride.
// CMSIS expects reversed coefficients and accumulates in a different order;
// this backend does NOT promise bitwise equivalence to FirF64.
class CmsisFirF64 {
    std::vector<double> reversed_,state_;
    arm_fir_instance_f64 fir_{};
    arm_fir_decimate_instance_f64 decimator_{};
    std::size_t maximum_=0;
    unsigned stride_=1;
public:
    CmsisFirF64()=default;
    CmsisFirF64(const CmsisFirF64&)=delete;
    CmsisFirF64& operator=(const CmsisFirF64&)=delete;
    CmsisFirF64(CmsisFirF64&&)=default;
    CmsisFirF64& operator=(CmsisFirF64&&)=default;
    void configure(const std::vector<double>& coeffs,std::size_t maximum,unsigned stride=1) {
        const auto extent=fir_detail::stateSize(coeffs.size(),maximum,stride);
        reversed_.assign(coeffs.rbegin(),coeffs.rend());state_.assign(extent,0.);
        maximum_=maximum;stride_=stride;
        if(stride==1)arm_fir_init_f64(&fir_,uint16_t(coeffs.size()),reversed_.data(),state_.data(),uint32_t(maximum));
        else if(arm_fir_decimate_init_f64(&decimator_,uint16_t(coeffs.size()),uint8_t(stride),reversed_.data(),state_.data(),uint32_t(maximum))!=ARM_MATH_SUCCESS)
            throw std::invalid_argument("CMSIS decimator rejected dimensions");
    }
    void reserve(std::size_t maximum) {
        if(maximum<=maximum_)return;
        const auto extent=fir_detail::stateSize(reversed_.size(),maximum,stride_);
        state_.resize(extent,0.);maximum_=maximum;
        if(stride_==1)fir_.pState=state_.data();else decimator_.pState=state_.data();
    }
    void reset() noexcept {std::fill(state_.begin(),state_.end(),0.);}
    std::size_t storageBytes() const noexcept {return (reversed_.capacity()+state_.capacity())*sizeof(double);}
    bool process(const double* input,double* output,std::size_t count) noexcept {
        if(reversed_.empty() || count>maximum_ || count%stride_)return false;
        if(!count)return true;
        if(!input || !output)return false;
        if(stride_==1)arm_fir_f64(&fir_,input,output,uint32_t(count));
        else arm_fir_decimate_f64(&decimator_,input,output,uint32_t(count));
        return true;
    }
};
}} // namespace dsp_lab::runtime
