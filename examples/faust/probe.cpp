// SPDX-License-Identifier: MIT
// Exploratory finite-input kernel study. No plugin or realtime qualification.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <faust/dsp/dsp.h>
#include <faust/gui/MapUI.h>
#include <faust/gui/meta.h>
#include <dsp_lab/runtime.hpp>
#include <dsp_lab/benchmark.hpp>
#include "generated.hpp"

// Native block contract mirrors generated compute: planar float buffers,
// caller-owned storage, retained state, controls changed only between blocks.
struct Native {
    float state=0,x1=0,x2=0,y1=0,y2=0;
    float coefficient=.01f, attack=.1f, release=.001f;
    float b0=.2f,b1=.1f,b2=.05f,a1=-.5f,a2=.1f;
    void clear() {state=x1=x2=y1=y2=0;}
    void compute(int n, float** input, float** output) {
        for(int i=0;i<n;++i) {
            const float x=input[0][i]; float y;
#if WORKLOAD == 0
            y=state=dsp_lab::runtime::smooth(state,x,coefficient);
#elif WORKLOAD == 1
            y=dsp_lab::runtime::biquadValue<dsp_lab::runtime::BiquadArithmetic::sequential>(x,b0,b1,b2,a1,a2,x1,x2,y1,y2);
            x2=x1; x1=x; y2=y1; y1=y;
#else
            y=state=dsp_lab::runtime::asymmetricEnvelope(state,x,attack,release);
#endif
            output[0][i]=y;
        }
    }
};
int main(int argc,char** argv) {
    if(argc!=3) throw std::invalid_argument("probe native|faust block-size");
    const int n=std::stoi(argv[2]);
    if(n<1 || n>4096) throw std::invalid_argument("block must be 1..4096");
    std::array<float,4096> in{},out{},expected{};
    // Integer-generated, reproducible finite fixture with impulses, steps,
    // bipolar noise and silence. Generation is outside measured intervals.
    unsigned rng=47;
    for(int i=0;i<n;++i) {rng=1664525u*rng+1013904223u; in[i]=float(int(rng>>8)-8388608)/8388608.f;}
    Generated candidate; candidate.init(48000); MapUI ui; candidate.buildUserInterface(&ui);
    Native reference;
    float *ip=in.data(), *op=out.data(), *ep=expected.data();
    std::size_t mismatches=0; double maxError=0; bool finite=true;
    // 256 successive blocks, control jumps, long silence and explicit reset.
    for(int block=0;block<256;++block) {
        if(block==128){reference.clear();candidate.instanceClear();}
        reference.coefficient=block<64?.01f:.2f;
#if WORKLOAD == 0
        ui.setParamValue("coefficient",reference.coefficient);
#endif
        for(int i=0;i<n;++i) {
            rng=1664525u*rng+1013904223u;
            in[i]=block>=192?0.f:float(int(rng>>8)-8388608)/8388608.f;
#if WORKLOAD == 2
            in[i]=std::abs(in[i]);
#endif
            if(block==0) in[i]=i==0?1.f:0.f;
            if(block==1) in[i]=.5f;
        }
        reference.compute(n,&ip,&ep);candidate.compute(n,&ip,&op);
        for(int i=0;i<n;++i) {
            mismatches+=std::memcmp(&out[i],&expected[i],sizeof(float))!=0;
            finite=finite && std::isfinite(out[i]) && std::isfinite(expected[i]);
            maxError=std::max(maxError,std::abs(double(out[i])-expected[i]));
        }
    }
    // Reset both; restore nonzero input so silence/subnormal-only execution
    // cannot be mistaken for representative processing throughput.
    reference.clear();candidate.instanceClear();
    for(int i=0;i<n;++i){rng=1664525u*rng+1013904223u;in[i]=float(rng>>8)/16777216.f;}
    dsp_lab::benchmark::BatchTiming timing;
    if(std::string(argv[1])=="native")
        timing=dsp_lab::benchmark::measure_batch([&]{reference.compute(n,&ip,&op);},64,20000);
    else if(std::string(argv[1])=="faust")
        timing=dsp_lab::benchmark::measure_batch([&]{candidate.compute(n,&ip,&op);},64,20000);
    else throw std::invalid_argument("unknown backend");
    double checksum=0;for(int i=0;i<n;++i)checksum+=out[i];
    std::cout<<std::setprecision(17)<<"{\"wall_seconds\":"<<timing.wallSeconds
        <<",\"cpu_seconds\":"<<timing.cpuSeconds<<",\"iterations\":"<<timing.iterations
        <<",\"warmup_iterations\":"<<timing.warmupIterations<<",\"mismatched_samples\":"<<mismatches
        <<",\"compared_samples\":"<<256*n<<",\"maximum_absolute_error\":"<<maxError
        <<",\"finite\":"<<(finite?"true":"false")<<",\"cpu_clock\":\""<<dsp_lab::benchmark::process_cpu_clock_name()<<"\",\"checksum\":"<<checksum<<"}\n";
}
