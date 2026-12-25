// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_prepared_fft.hpp>
#include <cstdint>
#include <limits>

#if defined(__FAST_MATH__) || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
#error "Checked finite FFT requires ordinary nonfinite and floating-point semantics"
#endif

namespace dsp_lab::runtime {
// Optional arithmetic selection around the existing prepared plan. No copied
// setup/tables, sample history, audio queue, allocation or floating-point-mode
// changes. Processing/statistics access must be serialized on this wrapper.
template<std::size_t MaxSize, class T=float> class FinitePreparedRadix2FFT {
public:
    using Plan = PreparedRadix2FFT<MaxSize,T>;
    using Complex = typename Plan::Complex;
    struct Statistics {
        std::uint64_t finiteRuns=0, fallbackRuns=0, rejectedCalls=0;
    };
    static constexpr std::size_t capacity() noexcept { return MaxSize; }
    bool prepare(std::size_t logicalSize) noexcept {
        if (!plan_.prepare(logicalSize)) return false;
        statistics_={}; return true;
    }
    void reset() noexcept { plan_.reset(); statistics_={}; }
    bool prepared() const noexcept { return plan_.prepared(); }
    std::size_t size() const noexcept { return plan_.size(); }
    Statistics statistics() const noexcept { return statistics_; }
    void resetStatistics() noexcept { statistics_={}; }

    bool runPrefix(Complex* values, std::size_t available, std::size_t logicalSize,
                   bool inverse=false) const noexcept {
        if (plan_.tryRunFinitePrefix(values,available,logicalSize,inverse)) {
            increment(statistics_.finiteRuns); return true;
        }
        // Literal original API after an entirely nonmutating finite decline.
        const bool accepted=plan_.runPrefix(values,available,logicalSize,inverse);
        increment(accepted?statistics_.fallbackRuns:statistics_.rejectedCalls);
        return accepted;
    }
    bool run(Complex* values, std::size_t available, bool inverse=false) const noexcept {
        return runPrefix(values,available,size(),inverse);
    }
    bool runPrefix(std::array<Complex,MaxSize>& values, std::size_t logicalSize,
                   bool inverse=false) const noexcept {
        return runPrefix(values.data(),values.size(),logicalSize,inverse);
    }
    bool run(std::array<Complex,MaxSize>& values, bool inverse=false) const noexcept {
        return run(values.data(),values.size(),inverse);
    }
    bool forward(Complex* values, std::size_t available) const noexcept {
        return run(values,available);
    }
    bool inverse(Complex* values, std::size_t available) const noexcept {
        return run(values,available,true);
    }
    bool forward(Complex* values, std::size_t available, std::size_t logicalSize) const noexcept {
        return runPrefix(values,available,logicalSize);
    }
    bool inverse(Complex* values, std::size_t available, std::size_t logicalSize) const noexcept {
        return runPrefix(values,available,logicalSize,true);
    }
    bool forward(std::array<Complex,MaxSize>& values) const noexcept { return run(values); }
    bool inverse(std::array<Complex,MaxSize>& values) const noexcept { return run(values,true); }
    bool forward(std::array<Complex,MaxSize>& values, std::size_t logicalSize) const noexcept {
        return runPrefix(values,logicalSize);
    }
    bool inverse(std::array<Complex,MaxSize>& values, std::size_t logicalSize) const noexcept {
        return runPrefix(values,logicalSize,true);
    }
private:
    static void increment(std::uint64_t& value) noexcept {
        if (value!=std::numeric_limits<std::uint64_t>::max()) ++value;
    }
    Plan plan_{};
    mutable Statistics statistics_{};
};
} // namespace dsp_lab::runtime
