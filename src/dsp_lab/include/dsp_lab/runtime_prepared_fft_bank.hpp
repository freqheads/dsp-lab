// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_prepared_fft.hpp>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace dsp_lab::runtime {
namespace prepared_fft_bank_detail {
struct Empty {};
constexpr std::size_t countPlans(std::size_t first,std::size_t last) noexcept {
    std::size_t count=0;
    for(auto n=first;n>=2&&n<=last;) {
        ++count;if(n>last/2)break;n*=2;
    }
    return count;
}
// Heterogeneous owned capacities, not an array of maximum-capacity plans.
template<std::size_t Current,std::size_t MaxSize,class T> struct Owners {
    using Complex=std::complex<T>;
    PreparedRadix2FFT<Current,T> plan{};
    using Tail=std::conditional_t<(Current<MaxSize),Owners<Current*2,MaxSize,T>,Empty>;
    Tail tail{};
    void prepareThrough(std::size_t maximum) noexcept {
        // Current is a validated compile-time power of two and equals this
        // child's capacity: its original prepare cannot reject this geometry.
        if (Current<=maximum) (void)plan.prepare(Current);
        else plan.reset();
        if constexpr(Current<MaxSize) tail.prepareThrough(maximum);
    }
    void reset() noexcept {
        plan.reset();
        if constexpr(Current<MaxSize) tail.reset();
    }
    bool runPrefix(Complex* values,std::size_t available,std::size_t n,bool inverse) const noexcept {
        if(n==Current)return plan.runPrefix(values,available,n,inverse);
        if constexpr(Current<MaxSize)return tail.runPrefix(values,available,n,inverse);
        return false;
    }
    bool readRoot(std::size_t n,std::size_t index,Complex& output) const noexcept {
        if(n==Current)return plan.readPreparedRoot(index,output);
        if constexpr(Current<MaxSize)return tail.readRoot(n,index,output);
        return false;
    }
    bool readReverse(std::size_t n,std::size_t index,std::size_t& output) const noexcept {
        if(n==Current)return plan.readPreparedReverse(index,output);
        if constexpr(Current<MaxSize)return tail.readReverse(n,index,output);
        return false;
    }
};
} // namespace prepared_fft_bank_detail

// Explicit per-size ordinary-complex plan bank. All setup is outside processing;
// dispatch reuses each original combined runPrefix, with no geometry change.
template<std::size_t MinSize,std::size_t MaxSize,class T=float>
class PreparedRadix2FFTBank {
    static constexpr bool validSizes=MinSize>=2&&(MinSize&(MinSize-1))==0&&
        MaxSize>=MinSize&&(MaxSize&(MaxSize-1))==0&&
        MaxSize<=std::numeric_limits<std::size_t>::max()/2;
    static_assert(validSizes,"FFT bank capacities must be ordered bounded powers of two >=2");
    static_assert(std::is_same<T,float>::value||std::is_same<T,double>::value,
                  "FFT bank sample type must be float or double");
public:
    using Complex=std::complex<T>;
    static constexpr std::size_t capacity() noexcept {return MaxSize;}
    static constexpr std::size_t minimumSize() noexcept {return MinSize;}
    static constexpr std::size_t planCount() noexcept {
        return prepared_fft_bank_detail::countPlans(MinSize,MaxSize);
    }
    struct Statistics {
        std::array<std::uint64_t,prepared_fft_bank_detail::countPlans(MinSize,MaxSize)> runsBySize{};
        std::uint64_t rejectedCalls=0;
    };
    bool prepare(std::size_t maximum=MaxSize) noexcept {
        if(!supported(maximum))return false;
        owners_.prepareThrough(maximum);
        size_=maximum;statistics_={};return true;
    }
    void reset() noexcept {owners_.reset();size_=0;statistics_={};}
    bool prepared() const noexcept {return size_!=0;}
    std::size_t size() const noexcept {return size_;}
    std::size_t preparedPlanCount() const noexcept {
        if(!size_)return 0;
        std::size_t count=1;for(auto n=MinSize;n<size_;n*=2)++count;return count;
    }
    Statistics statistics() const noexcept {return statistics_;}
    void resetStatistics() noexcept {statistics_={};}
    bool runPrefix(Complex* values,std::size_t available,std::size_t n,bool inverse=false) const noexcept {
        if(!size_||!supported(n)||n>size_||!values||available<n) {
            increment(statistics_.rejectedCalls);return false;
        }
        const bool accepted=owners_.runPrefix(values,available,n,inverse);
        if(accepted) {
            std::size_t index=0;for(auto length=MinSize;length<n;length*=2)++index;
            increment(statistics_.runsBySize[index]);
        } else increment(statistics_.rejectedCalls);
        return accepted;
    }
    bool run(Complex* values,std::size_t available,bool inverse=false) const noexcept {
        return runPrefix(values,available,size_,inverse);
    }
    bool runPrefix(std::array<Complex,MaxSize>& values,std::size_t n,bool inverse=false) const noexcept {
        return runPrefix(values.data(),values.size(),n,inverse);
    }
    bool run(std::array<Complex,MaxSize>& values,bool inverse=false) const noexcept {
        return run(values.data(),values.size(),inverse);
    }
    bool forward(Complex* values,std::size_t available) const noexcept {return run(values,available);}
    bool inverse(Complex* values,std::size_t available) const noexcept {return run(values,available,true);}
    bool forward(Complex* values,std::size_t available,std::size_t n) const noexcept {return runPrefix(values,available,n);}
    bool inverse(Complex* values,std::size_t available,std::size_t n) const noexcept {return runPrefix(values,available,n,true);}
    bool forward(std::array<Complex,MaxSize>& values) const noexcept {return run(values);}
    bool inverse(std::array<Complex,MaxSize>& values) const noexcept {return run(values,true);}
    bool forward(std::array<Complex,MaxSize>& values,std::size_t n) const noexcept {return runPrefix(values,n);}
    bool inverse(std::array<Complex,MaxSize>& values,std::size_t n) const noexcept {return runPrefix(values,n,true);}

    // Setup-only diagnostics: actual selected child tables, copied one entry.
    bool readPreparedRoot(std::size_t n,std::size_t index,Complex& output) const noexcept {
        return size_&&supported(n)&&n<=size_&&owners_.readRoot(n,index,output);
    }
    bool readPreparedReverse(std::size_t n,std::size_t index,std::size_t& output) const noexcept {
        return size_&&supported(n)&&n<=size_&&owners_.readReverse(n,index,output);
    }
private:
    static bool supported(std::size_t n) noexcept {return n>=MinSize&&n<=MaxSize&&(n&(n-1))==0;}
    static void increment(std::uint64_t& value) noexcept {if(value!=std::numeric_limits<std::uint64_t>::max())++value;}
    using Owners=std::conditional_t<validSizes,prepared_fft_bank_detail::Owners<MinSize,MaxSize,T>,prepared_fft_bank_detail::Empty>;
    Owners owners_{};
    std::size_t size_=0;
    mutable Statistics statistics_{};
};
} // namespace dsp_lab::runtime
