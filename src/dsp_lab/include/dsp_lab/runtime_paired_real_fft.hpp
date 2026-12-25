// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_prepared_fft.hpp>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace dsp_lab::runtime {
// Two real transforms through one prepared complex transform. This is an
// optional numerical boundary; equivalence to two complex FFTs is bounded,
// not bitwise. Caller owns workspace and the plan, and serializes their use.
template<std::size_t Capacity, class T=double,
         class PlanType=PreparedRadix2FFT<Capacity,T>> struct PairedRealFFT {
    using Complex=std::complex<T>;
    using Plan=PlanType;
    static_assert(std::is_same<T,float>::value||std::is_same<T,double>::value,
                  "paired FFT requires float or double");
    // The explicit ratio bounds cancellation. A zero channel is handled
    // separately and published as exact +0; no epsilon gate is substituted.
    static bool forward(const Plan& plan, const Complex* left,
                        const Complex* right, std::size_t available,
                        Complex* outLeft, Complex* outRight,
                        Complex* work, std::size_t workAvailable,
                        std::size_t n, T maximumMagnitudeRatio) noexcept {
        if(!valid(plan,left,right,available,outLeft,outRight,work,workAvailable,n,
                  maximumMagnitudeRatio))return false;
        T lmax=0,rmax=0;
        const T bound=std::numeric_limits<T>::max()/(T(16)*T(n));
        for(std::size_t i=0;i<n;++i){
            if(left[i].imag()!=T(0)||right[i].imag()!=T(0)||
               !finiteBounded(left[i],bound)||!finiteBounded(right[i],bound))return false;
            lmax=std::max(lmax,std::abs(left[i].real()));
            rmax=std::max(rmax,std::abs(right[i].real()));
        }
        if(!ratioEligible(lmax,rmax,maximumMagnitudeRatio))return false;
        const bool lzero=lmax==T(0),rzero=rmax==T(0);
        for(std::size_t i=0;i<n;++i)
            work[i]={left[i].real(),right[i].real()};
        if(!plan.runPrefix(work,workAvailable,n,false))return false;
        for(std::size_t i=0;i<n;++i){
            const auto l=leftBin(work,n,i,lzero,rzero);
            const auto r=rightBin(work,n,i,lzero,rzero);
            if(!finiteBounded(l,std::numeric_limits<T>::max())||
               !finiteBounded(r,std::numeric_limits<T>::max()))return false;
        }
        for(std::size_t i=0;i<n;++i){
            outLeft[i]=leftBin(work,n,i,lzero,rzero);
            outRight[i]=rightBin(work,n,i,lzero,rzero);
        }
        return true;
    }
    // Inputs must be exactly Hermitian, including real DC/Nyquist. inputScale
    // is applied to each input coefficient before packing. The plan's inverse
    // normalization remains exactly 1/N. Outputs are real-valued Complexs.
    static bool inverse(const Plan& plan, const Complex* left,
                        const Complex* right, std::size_t available,
                        Complex* outLeft, Complex* outRight,
                        Complex* work, std::size_t workAvailable,
                        std::size_t n, T maximumMagnitudeRatio,
                        T inputScale=T(1)) noexcept {
        if(!valid(plan,left,right,available,outLeft,outRight,work,workAvailable,n,
                  maximumMagnitudeRatio)||!std::isfinite(inputScale)||inputScale<=T(0))return false;
        T lmax=0,rmax=0;
        const T bound=std::numeric_limits<T>::max()/
            (T(16)*T(n)*std::max(T(1),inputScale));
        for(std::size_t i=0;i<n;++i){
            if(!finiteBounded(left[i],bound)||!finiteBounded(right[i],bound)||
               left[i]!=std::conj(left[(n-i)%n])||
               right[i]!=std::conj(right[(n-i)%n]))return false;
            lmax=std::max(lmax,std::max(std::abs(left[i].real()),std::abs(left[i].imag())));
            rmax=std::max(rmax,std::max(std::abs(right[i].real()),std::abs(right[i].imag())));
        }
        if(!ratioEligible(lmax,rmax,maximumMagnitudeRatio))return false;
        for(std::size_t i=0;i<n;++i){
            // Keep the consumer's original coefficient scaling boundary.
            const Complex l=inputScale==T(1)?left[i]:left[i]*inputScale;
            const Complex r=inputScale==T(1)?right[i]:right[i]*inputScale;
            work[i]={l.real()-r.imag(),l.imag()+r.real()};
        }
        if(!plan.runPrefix(work,workAvailable,n,true))return false;
        for(std::size_t i=0;i<n;++i)
            if(!finiteBounded(work[i],std::numeric_limits<T>::max()))return false;
        const bool lzero=lmax==T(0),rzero=rmax==T(0);
        for(std::size_t i=0;i<n;++i){
            outLeft[i]={lzero?T(0):work[i].real(),T(0)};
            outRight[i]={rzero?T(0):work[i].imag(),T(0)};
        }
        return true;
    }
private:
    static bool ratioEligible(T a,T b,T limit) noexcept {
        return a==T(0)||b==T(0)||std::min(a,b)>=std::max(a,b)/limit;
    }
    static bool finiteBounded(Complex v,T limit) noexcept {
        return std::isfinite(v.real())&&std::isfinite(v.imag())&&
            std::abs(v.real())<=limit&&std::abs(v.imag())<=limit;
    }
    static bool overlap(const Complex* a,const Complex* b,std::size_t n) noexcept {
        const auto x=reinterpret_cast<std::uintptr_t>(a),y=reinterpret_cast<std::uintptr_t>(b);
        const auto bytes=n*sizeof(Complex);
        return x<=y?y-x<bytes:x-y<bytes;
    }
    static bool valid(const Plan& plan,const Complex* l,const Complex* r,
                      std::size_t available,Complex* ol,Complex* oright,
                      Complex* work,std::size_t workAvailable,std::size_t n,
                      T ratio) noexcept {
        return plan.prepared()&&n>=2&&n<=plan.size()&&n<=Capacity&&
            (n&(n-1))==0&&available>=n&&workAvailable>=n&&l&&r&&ol&&oright&&work&&
            std::isfinite(ratio)&&ratio>=T(1)&&!overlap(ol,oright,n)&&
            !overlap(work,l,n)&&!overlap(work,r,n)&&!overlap(work,ol,n)&&
            !overlap(work,oright,n);
    }
    static Complex leftBin(const Complex* z,std::size_t n,std::size_t k,
                           bool lzero,bool) noexcept {
        if(lzero)return {};
        const auto a=z[k],b=std::conj(z[(n-k)%n]);
        return (a+b)*T(.5);
    }
    static Complex rightBin(const Complex* z,std::size_t n,std::size_t k,
                            bool,bool rzero) noexcept {
        if(rzero)return {};
        const auto a=z[k]-std::conj(z[(n-k)%n]);
        return {a.imag()*T(.5),-a.real()*T(.5)};
    }
};
} // namespace dsp_lab::runtime
