// SPDX-License-Identifier: MIT
// Optional external FFT study; setup allocation excluded, bridge copies included.
#include <array>
#include <complex>
#include <cstring>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <dsp_lab/runtime_fft.hpp>
#include <dsp_lab/benchmark.hpp>
#if defined(CLASSIC)
#include <signalsmith-dsp/fft.h>
using ExternalFFT=signalsmith::fft::FFT<float>;
#else
#include <signalsmith-linear/fft.h>
using ExternalFFT=signalsmith::linear::Pow2FFT<float>;
#endif
constexpr int N=2048;
using Buffer=std::array<std::complex<float>,N>;
// Match the current in-place interface. Out-of-place external execution needs
// scratch and a copy back; inverse normalization is explicit, not inferred.
struct External {
    ExternalFFT plan{N}; Buffer scratch{};
    void run(Buffer &values,bool inverse=false) {
        if(inverse)plan.ifft(values.data(),scratch.data());
        else plan.fft(values.data(),scratch.data());
        for(int i=0;i<N;++i) values[i]=inverse?scratch[i]*(1.f/N):scratch[i];
    }
};
int main(int argc,char** argv){
    if(argc!=2)throw std::invalid_argument("probe native|candidate");
    dsp_lab::runtime::Radix2FFT<N,float> baseline; External candidate;
    Buffer input{},a{},b{}; unsigned rng=47;
    std::size_t mismatches=0;double maximum=0,roundtrip=0;bool finite=true;
    for(int test=0;test<5;++test){
        for(int i=0;i<N;++i){
            rng=1664525u*rng+1013904223u;
            input[i]={float(int(rng>>8)-8388608)/8388608.f,0};
            if(test==0)input[i]={i==0?1.f:0.f,0};
            if(test==1)input[i]={0,0};
            if(test==2)input[i]={.5f,0};
        }
        a=b=input;baseline.run(a);candidate.run(b);
        for(int i=0;i<N;++i){
            mismatches+=std::memcmp(&a[i],&b[i],sizeof(a[i]))!=0;
            maximum=std::max(maximum,double(std::abs(a[i]-b[i])));
            finite=finite&&std::isfinite(std::abs(b[i]));
        }
        candidate.run(b,true);
        for(int i=0;i<N;++i)roundtrip=std::max(roundtrip,double(std::abs(b[i]-input[i])));
    }
    dsp_lab::benchmark::BatchTiming t;
    if(std::string(argv[1])=="native")t=dsp_lab::benchmark::measure_batch([&]{a=input;baseline.run(a);baseline.run(a,true);},32,4000);
    else if(std::string(argv[1])=="candidate")t=dsp_lab::benchmark::measure_batch([&]{a=input;candidate.run(a);candidate.run(a,true);},32,4000);
    else throw std::invalid_argument("unknown backend");
    double checksum=0;for(const auto &x:a)checksum+=x.real();
    std::cout<<std::setprecision(17)<<"{\"wall_seconds\":"<<t.wallSeconds
      <<",\"cpu_seconds\":"<<t.cpuSeconds<<",\"iterations\":"<<t.iterations
      <<",\"warmup_iterations\":"<<t.warmupIterations<<",\"mismatched_complex_bins\":"<<mismatches
      <<",\"compared_complex_bins\":"<<5*N<<",\"maximum_complex_absolute_error\":"<<maximum
      <<",\"maximum_roundtrip_error\":"<<roundtrip<<",\"finite\":"<<(finite?"true":"false")
      <<",\"cpu_clock\":\""<<dsp_lab::benchmark::process_cpu_clock_name()<<"\",\"checksum\":"<<checksum<<"}\n";
}
