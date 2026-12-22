// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <limits>
#include <complex>
#include <cstddef>
#include <utility>
namespace dsp_lab::runtime {
// Precondition: size is a power of two >=2; values has size entries, roots
// has size/2 forward twiddles. Caller owns tables, windowing and permutation.
// No allocation, normalization, or changes to entries beyond size.
template <class Values, class Roots>
inline void fftButterflies(Values &values, std::size_t size, const Roots &roots,
                           bool inverse = false) noexcept {
    for (std::size_t length = 2; length <= size; length *= 2) {
        const auto half = length / 2, stride = size / length;
        for (std::size_t offset = 0; offset < size; offset += length)
            for (std::size_t i = 0; i < half; ++i) {
                const auto w = inverse ? std::conj(roots[i * stride]) : roots[i * stride];
                const auto a = values[offset + i];
                const auto b = values[offset + i + half] * w;
                values[offset + i] = a + b;
                values[offset + i + half] = a - b;
            }
    }
}
// Apply a valid caller-owned bit-reversal permutation in place.
template <class Values, class Indices>
inline void fftBitReverse(Values &values, std::size_t size, const Indices &reverse) noexcept {
    for (std::size_t i = 0; i < size; ++i)
        if (i < static_cast<std::size_t>(reverse[i]))
            std::swap(values[i], values[reverse[i]]);
}
// Fixed-size, self-contained FFT plan. Retaining the combined run body matters:
// separating its permutation/butterfly/scaling calls changes GCC's inlining and
// complex-arithmetic lowering in some complete engines, even when isolated FFT
// probes match. This entry point preserves that original numerical boundary.
// Construction prepares tables without heap allocation; run is const and uses
// only the supplied buffer, so one prepared plan can serve independent buffers.
template <int Size, class T=float> class Radix2FFT {
    static_assert(Size>=2 && (Size&(Size-1))==0,"FFT size must be a power of two");
    static_assert(Size<=std::numeric_limits<int>::max()/2,"FFT size exceeds signed loop range");
    static_assert(Size<=std::numeric_limits<int>::max()/(Size/2>1?Size/2-1:1),
                  "FFT twiddle index product exceeds signed range");
    std::array<int,Size> reverse_{};
    std::array<std::complex<T>,Size/2> roots_{};
public:
    // Forward twiddles use T arithmetic throughout, matching the selected
    // precision. Setup-only transcendental work; no processing allocation.
    Radix2FFT(){
        constexpr T pi=T(3.14159265358979323846);
        constexpr int bits=[](){int n=Size,b=0;while(n>1){n>>=1;++b;}return b;}();
        for(int i=0;i<Size;++i){int a=i,r=0;for(int b=0;b<bits;++b){r=(r<<1)|(a&1);a>>=1;}reverse_[i]=r;}
        for(int k=0;k<Size/2;++k)roots_[k]={std::cos(-2*pi*k/Size),std::sin(-2*pi*k/Size)};
    }
    // Natural-order input/output; forward unnormalized, inverse normalized 1/N.
    // The plan owns no signal history and needs no reset. Buffer ownership and
    // window/overlap/add scheduling remain entirely with the caller.
    void run(std::array<std::complex<T>,Size>& a,bool inverse=false) const noexcept {
        for(int i=0;i<Size;++i)if(i<reverse_[i])std::swap(a[i],a[reverse_[i]]);
#if defined(__clang__)
        // Clang preserves the original output with stage-invariant indexing.
        for(int len=2;len<=Size;len*=2){
            const int half=len/2,stride=Size/len;
            for(int i=0;i<Size;i+=len)for(int j=0;j<half;++j){
                const auto w=inverse?std::conj(roots_[j*stride]):roots_[j*stride];
                const auto u=a[i+j],v=a[i+j+half]*w;a[i+j]=u+v;a[i+j+half]=u-v;
            }
        }
#else
        // GCC can change complex-arithmetic contraction after that integer-only
        // rewrite. Retain its original combined loop and numerical context.
        for(int len=2;len<=Size;len*=2)for(int i=0;i<Size;i+=len)for(int j=0;j<len/2;++j){
            const auto w=inverse?std::conj(roots_[j*Size/len]):roots_[j*Size/len];
            const auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;
        }
#endif
        if(inverse)for(auto& v:a)v*=T(1)/Size;
    }
};
} // namespace dsp_lab::runtime
