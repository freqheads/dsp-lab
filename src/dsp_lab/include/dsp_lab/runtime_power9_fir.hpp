// SPDX-License-Identifier: MIT
// Setup conversion and direct FIR/evaluation kernels derived from qualified worker043.
// This header remains an optional experimental mechanism, not consumer admission.
#pragma once
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <algorithm>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

namespace dsp_lab::runtime::detail {

// Rows are powers x^j, columns are Chebyshev coefficients c_k.
// p_j = sum_k matrix[j][k]*c_k, x=2*fraction-1.
// Integer entries are exact in binary64. This converts FIR COEFFICIENTS during
// setup; it must not be used to transform cached frames for every read.
inline constexpr std::array<std::array<int,10>,10> power9Matrix{{
    {{1,0,-1,0,1,0,-1,0,1,0}},
    {{0,1,0,-3,0,5,0,-7,0,9}},
    {{0,0,2,0,-8,0,18,0,-32,0}},
    {{0,0,0,4,0,-20,0,56,0,-120}},
    {{0,0,0,0,8,0,-48,0,160,0}},
    {{0,0,0,0,0,16,0,-112,0,432}},
    {{0,0,0,0,0,0,32,0,-256,0}},
    {{0,0,0,0,0,0,0,64,0,-576}},
    {{0,0,0,0,0,0,0,0,128,0}},
    {{0,0,0,0,0,0,0,0,0,256}}
}};

template<std::size_t Taps=64>
class PreparedPower9Fir {
public:
    using Coefficients=std::array<std::array<double,10>,Taps>;
    using Pair=std::array<double,2>;
    using Frame=std::array<Pair,10>;
    // tap0 is raw age1 (newest); tap63 is raw age64, matching current push.
    using Window=std::array<std::array<float,2>,Taps>;
    struct ConversionSummary {
        double sourceL1=0.;
        double powerL1=0.;
        // Sum_jk |matrix[j][k]*c_k|; quantifies conversion cancellation.
        double weightedAbsoluteL1Upper=0.;
        double conversionAbsoluteErrorL1Upper=0.;
        // max_j sum_k |matrix[j][k]*c_k| / |stored p_j|.
        // Infinity is retained for a cancelled nonzero row, not hidden/rejected.
        double maximumStoredCoefficientCondition=0.;
    };
    template<class ExistingPlan>
    bool prepareFromExistingPlan(const ExistingPlan& source) noexcept {
        return source.ready() && prepare(source.coefficients());
    }
    bool prepare(const Coefficients& source) noexcept {
        // The analytic gamma5 conversion bound below requires round-to-nearest.
        // An explicit setup-only coefficient range keeps every conversion and
        // bound intermediate normal-or-zero, including in FZ mode. The source
        // values are binary64, so a nonzero cancellation residue is an integer
        // multiple of at least 2^-852 in this range. No runtime owner is implied.
        if(std::fegetround()!=FE_TONEAREST)return false;
        Coefficients next{};ConversionSummary report{};
        constexpr double u=0x1p-53;
        const double gamma5=up((5.*u)/(1.-5.*u));
        for(std::size_t tap=0;tap<Taps;++tap){
            for(double c:source[tap]){
                if(!normalOrZero(c)||(c!=0.&&(std::abs(c)<0x1p-800||std::abs(c)>0x1p800)))return false;
                report.sourceL1=upAdd(report.sourceL1,std::abs(c));
            }
            for(std::size_t j=0;j<10;++j){
                double p=0.,absoluteUpper=0.;
                for(std::size_t k=0;k<10;++k){
                    const int m=power9Matrix[j][k];if(m==0)continue;
                    absoluteUpper=upAdd(absoluteUpper,upMul(double(std::abs(m)),std::abs(source[tap][k])));
                    p=std::fma(double(m),source[tap][k],p);
                    if(!normalOrZero(p))return false;
                }
                if(!std::isfinite(absoluteUpper))return false;
                next[tap][j]=p;
                report.powerL1=upAdd(report.powerL1,std::abs(p));
                report.weightedAbsoluteL1Upper=upAdd(report.weightedAbsoluteL1Upper,absoluteUpper);
                report.conversionAbsoluteErrorL1Upper=upAdd(report.conversionAbsoluteErrorL1Upper,upMul(gamma5,absoluteUpper));
                const double condition=p==0.?(absoluteUpper==0.?0.:std::numeric_limits<double>::infinity()):up(absoluteUpper/std::abs(p));
                report.maximumStoredCoefficientCondition=std::max(report.maximumStoredCoefficientCondition,condition);
            }
        }
        if(!std::isfinite(report.sourceL1)||!std::isfinite(report.powerL1)||
           !std::isfinite(report.conversionAbsoluteErrorL1Upper))return false;
        coefficients_=next;summary_=report;ready_=true;return true;
    }
    bool ready()const noexcept{return ready_;}
    const Coefficients& coefficients()const noexcept{return coefficients_;}
    const ConversionSummary& summary()const noexcept{return summary_;}

    // Standalone frame kernel, not a history owner: no epoch/certificate/session
    // is implied. A future owner must run the existing guards before invoking
    // this loop and publish the result only after every normal-domain check.
    Frame makePowerFramePortable(const Window& samples)const noexcept{
        Frame out{};
        for(std::size_t tap=0;tap<Taps;++tap){
            const Pair values{double(samples[tap][0]),double(samples[tap][1])};
            for(std::size_t k=0;k<10;++k)for(std::size_t c=0;c<2;++c)
                out[k][c]=std::fma(coefficients_[tap][k],values[c],out[k][c]);
        }
        return out;
    }
    Frame makePowerFrameNeon(const Window& samples)const noexcept{
#if defined(__aarch64__)
        std::array<float64x2_t,10> sums;for(auto& s:sums)s=vdupq_n_f64(0.);
        for(std::size_t tap=0;tap<Taps;++tap){
            const Pair values{double(samples[tap][0]),double(samples[tap][1])};
            const auto pair=vld1q_f64(values.data());
            for(std::size_t k=0;k<10;++k)sums[k]=vfmaq_n_f64(sums[k],pair,coefficients_[tap][k]);
        }
        Frame out{};for(std::size_t k=0;k<10;++k)vst1q_f64(out[k].data(),sums[k]);return out;
#else
        return makePowerFramePortable(samples);
#endif
    }
    static Pair horner(const Frame& frame,double x)noexcept{
        Pair out=frame[9];
        for(std::size_t k=9;k>0;--k)for(std::size_t c=0;c<2;++c)
            out[c]=std::fma(out[c],x,frame[k-1][c]);
        return out;
    }
    static Pair hornerNeon(const Frame& frame,double x)noexcept{
#if defined(__aarch64__)
        auto out=vld1q_f64(frame[9].data());
        for(std::size_t k=9;k>0;--k)out=vfmaq_n_f64(vld1q_f64(frame[k-1].data()),out,x);
        Pair result{};vst1q_f64(result.data(),out);return result;
#else
        return horner(frame,x);
#endif
    }
    // Nine FMAs/channel and three shared powers; shorter dependency chain,
    // more temporaries. It is a distinct prospectively screened arithmetic.
    static Pair estrin(const Frame& a,double x)noexcept{
        const double x2=x*x,x4=x2*x2,x8=x4*x4;Pair out{};
        for(std::size_t c=0;c<2;++c){
            const double b0=std::fma(a[1][c],x,a[0][c]);
            const double b1=std::fma(a[3][c],x,a[2][c]);
            const double b2=std::fma(a[5][c],x,a[4][c]);
            const double b3=std::fma(a[7][c],x,a[6][c]);
            const double b4=std::fma(a[9][c],x,a[8][c]);
            const double c0=std::fma(b1,x2,b0),c1=std::fma(b3,x2,b2);
            out[c]=std::fma(b4,x8,std::fma(c1,x4,c0));
        }return out;
    }
private:
    // Setup classification must not execute floating-point comparison: FZ can
    // otherwise turn a subnormal input into zero before the rejection guard.
    // memcpy is the C++17 representation-safe bit transfer; signed zeros pass
    // without rewriting their source representation. No arithmetic is changed.
    static_assert(sizeof(double)==8 && sizeof(std::uint64_t)==8 &&
                  std::numeric_limits<double>::is_iec559 &&
                  std::numeric_limits<double>::radix==2 &&
                  std::numeric_limits<double>::digits==53 &&
                  std::numeric_limits<double>::min_exponent==-1021 &&
                  std::numeric_limits<double>::max_exponent==1024,
                  "PreparedPower9Fir requires IEEE754 binary64 double");
    static bool normalOrZero(double x)noexcept{
        std::uint64_t bits=0;std::memcpy(&bits,&x,sizeof(bits));
        const auto magnitude=bits&UINT64_C(0x7fffffffffffffff);
        const auto exponent=bits&UINT64_C(0x7ff0000000000000);
        return magnitude==0 || (exponent!=0 && exponent!=UINT64_C(0x7ff0000000000000));
    }
    static double up(double x)noexcept{
        return x==0.?0.:std::nextafter(x,std::numeric_limits<double>::infinity());
    }
    static double upAdd(double a,double b)noexcept{return up(a+b);}
    static double upMul(double a,double b)noexcept{return up(a*b);}
    Coefficients coefficients_{};ConversionSummary summary_{};bool ready_=false;
};
} // namespace dsp_lab::runtime::detail
