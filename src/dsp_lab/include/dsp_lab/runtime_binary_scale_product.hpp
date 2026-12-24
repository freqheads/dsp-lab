// SPDX-License-Identifier: MIT
#pragma once
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <type_traits>

namespace dsp_lab::runtime {
// Optional prepared normal-domain arithmetic. No consumer geometry or latency
// policy is inferred here. This draft must pass target contraction/FENV checks.
template<class T=double> class PreparedBinaryScaleProduct {
    static_assert(std::is_same<T,float>::value||std::is_same<T,double>::value,
                  "Binary scale product requires float or double");
    static_assert((sizeof(T)==4 && std::numeric_limits<T>::digits==24) ||
                  (sizeof(T)==8 && std::numeric_limits<T>::digits==53),
                  "Binary scale product requires binary32 or binary64 storage");
    using Bits=std::conditional_t<sizeof(T)==4,std::uint32_t,std::uint64_t>;
public:
    bool prepare(T period,std::size_t divisor) noexcept {
        if constexpr(!std::numeric_limits<T>::is_iec559 ||
                     std::numeric_limits<T>::radix!=2 || FLT_EVAL_METHOD!=0) {
            return false;
        } else {
            constexpr int digits=std::numeric_limits<T>::digits;
            constexpr int fractionBits=digits-1;
            constexpr int exponentBits=int(sizeof(T)*CHAR_BIT)-digits;
            constexpr Bits exponentMask=(Bits(1)<<exponentBits)-1;
            Bits bits=0;std::memcpy(&bits,&period,sizeof(period));
            const Bits encoded=(bits>>fractionBits)&exponentMask;
            if((bits>>(sizeof(T)*CHAR_BIT-1))!=0 || encoded==0 ||
               encoded==exponentMask || divisor<2 ||
               (divisor&(divisor-1))!=0)return false;
            if constexpr(std::numeric_limits<std::size_t>::digits>digits)
                if(divisor>(std::size_t(1)<<digits))return false;
            int power=0;
            for(auto n=divisor;n>1;n>>=1)++power;
            const int exponent=int(encoded)-(std::numeric_limits<T>::max_exponent-1);
            if(exponent<std::numeric_limits<T>::min_exponent-1+power ||
               exponent>std::numeric_limits<T>::max_exponent-2-power)return false;
            // This conversion/division is exact and normal in the proven range.
            const T factor=period/T(divisor);
            factor_=factor;divisor_=divisor;return true;
        }
    }
    void reset() noexcept {divisor_=0;}
    bool prepared() const noexcept {return divisor_!=0;}
    std::size_t divisor() const noexcept {return divisor_;}
    T factor() const noexcept {return factor_;}
    // The caller adds any offset only AFTER this rounded product. Actual target
    // proof must retain this boundary under the chosen contraction settings.
    bool tryProduct(std::size_t index,T& output) const noexcept {
        if(index>=divisor_ || divisor_==0)return false;
        const T value=std::fma(factor_,T(index),T(0));
        output=value;return true;
    }
private:
    T factor_=T(0);
    std::size_t divisor_=0;
};
} // namespace dsp_lab::runtime
