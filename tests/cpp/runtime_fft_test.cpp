// SPDX-License-Identifier: MIT
// Emit deterministic scalar bytes. Reference and candidate are built separately
// to keep the frozen combined FFT body out of the candidate's numerical context.
#include <dsp_lab/runtime_fft.hpp>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <limits>
#include <utility>

#if defined(DSP_LAB_FFT_FROZEN_REFERENCE)
namespace frozen {
// Frozen pre-stride Radix2FFT from DSP Lab 65cfb0854fab84ebabdca8ff998e928bbd2d1494,
// also captured by VoxShift cpu20-agent04. Keep setup and combined run unchanged;
// this is a regression oracle, not a second maintained runtime implementation.
template <int Size, class T=float> class Radix2FFT {
    static_assert(Size>=2 && (Size&(Size-1))==0,"FFT size must be a power of two");
    static_assert(Size<=std::numeric_limits<int>::max()/2,"FFT size exceeds signed loop range");
    static_assert(Size<=std::numeric_limits<int>::max()/(Size/2>1?Size/2-1:1),
                  "FFT twiddle index product exceeds signed range");
    std::array<int,Size> reverse_{};
    std::array<std::complex<T>,Size/2> roots_{};
public:
    Radix2FFT(){
        constexpr T pi=T(3.14159265358979323846);
        constexpr int bits=[](){int n=Size,b=0;while(n>1){n>>=1;++b;}return b;}();
        for(int i=0;i<Size;++i){int a=i,r=0;for(int b=0;b<bits;++b){r=(r<<1)|(a&1);a>>=1;}reverse_[i]=r;}
        for(int k=0;k<Size/2;++k)roots_[k]={std::cos(-2*pi*k/Size),std::sin(-2*pi*k/Size)};
    }
    void run(std::array<std::complex<T>,Size>& a,bool inverse=false) const noexcept {
        for(int i=0;i<Size;++i)if(i<reverse_[i])std::swap(a[i],a[reverse_[i]]);
        for(int len=2;len<=Size;len*=2)for(int i=0;i<Size;i+=len)for(int j=0;j<len/2;++j){
            const auto w=inverse?std::conj(roots_[j*Size/len]):roots_[j*Size/len];
            const auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;
        }
        if(inverse)for(auto& v:a)v*=T(1)/Size;
    }
};
}
namespace selected = frozen;
#else
namespace selected = dsp_lab::runtime;
#endif

template<int N,class T>
bool emit(const std::array<std::complex<T>,N>& values) {
    for(const auto& value:values) {
        // Serialize components explicitly; std::complex object padding is not
        // part of the output contract. Raw scalar bytes retain signed zero.
        const T components[2]{value.real(),value.imag()};
        if(!std::isfinite(components[0]) || !std::isfinite(components[1]) ||
           std::fwrite(components,sizeof(T),2,stdout)!=2) return false;
    }
    return true;
}

template<int N,class T>
bool probe() {
    const selected::Radix2FFT<N,T> fft;
    std::array<std::complex<T>,N> input{};
    for(int fixture=0;fixture<5;++fixture) {
        for(int i=0;i<N;++i) {
            if(fixture==0) input[i]={i%2?-T(0):T(0),i%2?T(0):-T(0)};
            else if(fixture==1) input[i]={i==(N>3?3:N-1)?T(1):T(0),T(0)};
            else if(fixture==2) input[i]={T(.17*std::sin(i*.123)),T(.11*std::cos(i*.235))};
            else if(fixture==3) input[i]={std::numeric_limits<T>::min()*T((i%3)-1),
                                          std::numeric_limits<T>::denorm_min()*T((i%3)-1)};
            else input[i]={T((i%19)-9)/T(11),T((i%13)-6)/T(7)};
        }
        auto forward=input;
        fft.run(forward);
        if(!emit<N,T>(forward)) return false;
        auto inverse=input;
        fft.run(inverse,true);
        if(!emit<N,T>(inverse)) return false;
        fft.run(forward,true);
        if(!emit<N,T>(forward)) return false;
    }
    return true;
}

int main() {
    const bool passed=probe<2,float>() && probe<4,float>() &&
        probe<32,float>() && probe<128,float>() && probe<2048,float>() &&
        probe<2,double>() && probe<4,double>() && probe<32,double>() &&
        probe<128,double>() && probe<2048,double>();
    return passed && std::fflush(stdout)==0 ? 0 : 1;
}
