// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_paired_real_fft.hpp>
#include <array>
#include <complex>
#include <cstdio>
using FFT=dsp_lab::runtime::PairedRealFFT<8192,double>;
static dsp_lab::runtime::PreparedRadix2FFT<8192,double> plan;
static std::array<std::complex<double>,8192> left{},right{},work{};
int main(){
    if(!plan.prepare(8192))return 1;
    left[0]={1.,0.};right[1]={.25,0.};
    if(!FFT::forward(plan,left.data(),right.data(),left.size(),left.data(),right.data(),work.data(),work.size(),512,16777216.))return 2;
    if(!FFT::inverse(plan,left.data(),right.data(),left.size(),left.data(),right.data(),work.data(),work.size(),512,16777216.))return 3;
    if(std::abs(left[0].real()-1.)>1e-12||std::abs(right[1].real()-.25)>1e-12)return 4;
    std::puts("Two-real transform roundtrip passed; no throughput claim");
}
