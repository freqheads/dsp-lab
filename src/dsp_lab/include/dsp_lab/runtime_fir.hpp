#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

namespace dsp_lab { namespace runtime {
namespace fir_detail {
inline std::size_t stateSize(std::size_t taps,std::size_t block,unsigned stride) {
    if(taps==0 || taps>65535 || block==0 || block>UINT32_MAX || stride==0 || stride>255 || block%stride)
        throw std::invalid_argument("FIR requires 1..65535 taps, 1..UINT32_MAX block, and a dividing stride 1..255");
    const auto limit=std::numeric_limits<std::size_t>::max()/sizeof(double);
    if(taps>limit || block>limit-taps+1)throw std::length_error("FIR state too large");
    return taps+block-1;
}
}

// Configure/reserve/reset outside processing. No allocations in process().
// Coefficients are newest-input first: y[n]=sum_k b[k]*x[n-k]. A stride M
// produces y[0],y[M],... and consumes the COMPLETE input block, including tails.
// Four independent output accumulators retain each output's newest-first sum
// order. Strict FP flags (including ffp-contract=off) are a caller policy.
class FirF64 {
    std::vector<double> coeffs_,state_;
    std::size_t maximum_=0;
    unsigned stride_=1;
public:
    void configure(const std::vector<double>& coeffs,std::size_t maximum,unsigned stride=1) {
        const auto extent=fir_detail::stateSize(coeffs.size(),maximum,stride);
        coeffs_=coeffs;state_.assign(extent,0.);maximum_=maximum;stride_=stride;
    }
    void reserve(std::size_t maximum) {
        if(maximum<=maximum_)return;
        const auto extent=fir_detail::stateSize(coeffs_.size(),maximum,stride_);
        state_.resize(extent,0.);maximum_=maximum;
    }
    void reset() noexcept {std::fill(state_.begin(),state_.end(),0.);}
    std::size_t storageBytes() const noexcept {return (coeffs_.capacity()+state_.capacity())*sizeof(double);}
    bool process(const double* input,double* output,std::size_t count) noexcept {
        if(coeffs_.empty() || count>maximum_ || count%stride_)return false;
        if(!count)return true;
        if(!input || !output)return false;
        const auto history=coeffs_.size()-1;
        std::copy_n(input,count,state_.data()+history);
        const auto outputs=count/stride_;
        std::size_t n=0;
        for(;n+3<outputs;n+=4) {
            const double* p=state_.data()+history+n*stride_;
            double a=0,b=0,c=0,d=0;
            for(std::size_t k=0;k<coeffs_.size();++k) {
                const auto j=static_cast<std::ptrdiff_t>(k);
                const double coefficient=coeffs_[k];
                a+=p[-j]*coefficient;
                b+=p[std::ptrdiff_t(stride_)-j]*coefficient;
                c+=p[std::ptrdiff_t(2*stride_)-j]*coefficient;
                d+=p[std::ptrdiff_t(3*stride_)-j]*coefficient;
            }
            output[n]=a;output[n+1]=b;output[n+2]=c;output[n+3]=d;
        }
        for(;n<outputs;++n) {
            const double* p=state_.data()+history+n*stride_;
            double value=0;
            for(std::size_t k=0;k<coeffs_.size();++k)value+=p[-static_cast<std::ptrdiff_t>(k)]*coeffs_[k];
            output[n]=value;
        }
        std::memmove(state_.data(),state_.data()+count,history*sizeof(double));
        return true;
    }
};

// Each phase receives b[phase],b[phase+factor],... . Coefficient scaling is
// explicit and belongs to the caller. Kernel follows FirF64's interface.
// Output is time-interleaved phase0..phaseM-1. Input/output MUST be disjoint.
template<class Kernel> class PolyphaseFirF64 {
    std::vector<Kernel> phases_;
    std::vector<double> scratch_;
    std::size_t maximum_=0;
public:
    void configure(const std::vector<double>& coefficients,unsigned factor,std::size_t maximum) {
        if(factor==0 || factor>255 || coefficients.size()<factor || maximum==0 || maximum>UINT32_MAX/factor)
            throw std::invalid_argument("Invalid polyphase factor/taps/block");
        fir_detail::stateSize(coefficients.size(),maximum*factor,factor);
        std::vector<Kernel> next(factor);
        for(unsigned phase=0;phase<factor;++phase) {
            std::vector<double> taps;
            for(std::size_t k=phase;k<coefficients.size();k+=factor)taps.push_back(coefficients[k]);
            next[phase].configure(taps,maximum);
        }
        phases_=std::move(next);scratch_.assign(maximum,0.);maximum_=maximum;
    }
    void reserve(std::size_t maximum) {
        if(maximum<=maximum_)return;
        if(phases_.empty() || maximum>UINT32_MAX/phases_.size())throw std::invalid_argument("Invalid polyphase capacity");
        fir_detail::stateSize(phases_.size(),maximum*phases_.size(),unsigned(phases_.size()));
        scratch_.resize(maximum);
        for(auto& phase:phases_)phase.reserve(maximum);
        maximum_=maximum;
    }
    void reset() noexcept {for(auto& phase:phases_)phase.reset();std::fill(scratch_.begin(),scratch_.end(),0.);}
    std::size_t storageBytes() const noexcept {
        std::size_t bytes=scratch_.capacity()*sizeof(double);
        for(const auto& phase:phases_)bytes+=phase.storageBytes();
        return bytes;
    }
    bool process(const double* input,double* output,std::size_t count) noexcept {
        if(phases_.empty() || count>maximum_)return false;
        if(!count)return true;
        if(!input || !output)return false;
        const auto a=reinterpret_cast<std::uintptr_t>(input),b=reinterpret_cast<std::uintptr_t>(output);
        if((a<=b && b-a<count*sizeof(double)) || (b<a && a-b<count*phases_.size()*sizeof(double)))return false;
        for(std::size_t phase=0;phase<phases_.size();++phase) {
            if(!phases_[phase].process(input,scratch_.data(),count))return false;
            for(std::size_t n=0;n<count;++n)output[n*phases_.size()+phase]=scratch_[n];
        }
        return true;
    }
};
}} // namespace dsp_lab::runtime
