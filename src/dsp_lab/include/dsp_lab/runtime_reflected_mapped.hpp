// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_pair.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace dsp_lab::runtime {
// Experimental bilinear mapped/reflected section with unity DC normalization.
// Caller supplies the exact mapped numerator and its original analog DC term C.
// Positive finite mapped endpoints and C are required. prepare() validates those
// static conditions. Cancellation changes floating-point rounding; not an exact
// replacement. Coefficient cadence, history, reset and exceptional fallback are
// caller-owned. No allocation/stateful processing/latency.
class ReflectedMappedDC {
public:
    bool prepare(const std::array<double,3>& n,double dcTerm) noexcept {
        valid_=std::isfinite(dcTerm)&&dcTerm>1.e-150&&dcTerm<1.e150;
        for (double x:n) valid_=valid_&&std::isfinite(x)&&std::abs(x)<1.e150;
        valid_=valid_&&n[0]>1.e-150&&n[2]>1.e-150;
        if(valid_) {
            numerator_={std::max(n[0],n[2])/dcTerm,n[1]/dcTerm,
                        std::min(n[0],n[2])/dcTerm};
            for(double x:numerator_) valid_=valid_&&std::isfinite(x)&&std::abs(x)<1.e150;
        }
        return valid_;
    }
    bool valid() const noexcept {return valid_;}
    struct Coefficients {double b0,b1,b2,a1,a2;};
    // u = mapping^2 * radius^2; v = mapping * radius * (-2 cos(angle)).
    // Returns false before assigning any result for exceptional/singular maps.
    bool design(double u,double v,Coefficients& c) const noexcept {
        const double sum=u+1.,difference=1.-u;
        const double av=std::abs(v),high=sum+av,low=sum-av;
        if(!valid_||!eligible(high,low))return false;
        const double inv=1./high;
        c={numerator_[0]*inv,numerator_[1]*inv,numerator_[2]*inv,
           (difference+difference)*inv,low*inv};
        return true;
    }
    struct PairCoefficients {DoublePair b0,b1,b2,a1,a2;};
    static bool designPair(const ReflectedMappedDC& a,const ReflectedMappedDC& b,
                           DoublePair u,DoublePair v,PairCoefficients& c) noexcept {
        const DoublePair one(1.);
        const DoublePair sum=u+one,difference=one-u;
        const DoublePair av(std::abs(v[0]),std::abs(v[1]));
        const DoublePair high=sum+av,low=sum-av;
        if(!a.valid_||!b.valid_||!eligible(high[0],low[0])||!eligible(high[1],low[1]))return false;
        const DoublePair inv=one/high;
        c={DoublePair(a.numerator_[0],b.numerator_[0])*inv,
           DoublePair(a.numerator_[1],b.numerator_[1])*inv,
           DoublePair(a.numerator_[2],b.numerator_[2])*inv,
           (difference+difference)*inv,low*inv};
        return true;
    }
private:
    static bool eligible(double high,double low) noexcept {
        return std::isfinite(high)&&high>1.e-150&&high<1.e150&&low>1.e-150;
    }
    std::array<double,3> numerator_{};
    bool valid_=false;
};
} // namespace dsp_lab::runtime
