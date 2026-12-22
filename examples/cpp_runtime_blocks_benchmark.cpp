// SPDX-License-Identifier: MIT
// Finite deterministic kernel workload for standalone paired host timings.
#include <dsp_lab/runtime_blocks.hpp>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#ifndef DSP_LAB_BENCH_CMSIS
#define DSP_LAB_BENCH_CMSIS 0
#endif
#ifndef DSP_LAB_BENCH_FUSED
#define DSP_LAB_BENCH_FUSED 0
#endif
int main(int argc,char**argv) {
    namespace rt=dsp_lab::runtime;
    constexpr auto backend=DSP_LAB_BENCH_CMSIS?rt::BlockBackend::cmsisNeon:rt::BlockBackend::portable;
    constexpr auto arithmetic=(DSP_LAB_BENCH_CMSIS||DSP_LAB_BENCH_FUSED)?
        rt::TransposedArithmetic::fused:rt::TransposedArithmetic::separate;
    rt::BiquadCascadeF64<3,backend,arithmetic> filter;
    for(unsigned s=0;s<3;++s)filter.setCoefficients(s,{.25,.5,.25,-.2,.3});
    std::array<double,128> input{},output{};
    std::array<float,128> first{},second{};
    for(unsigned i=0;i<128;++i){
        input[i]=.3*std::sin(i*.17)+.2*std::cos(i*.37);
        first[i]=float(input[i]);second[i]=float(.99999+i*.0000001);
    }
    const int mode=argc>1?std::atoi(argv[1]):0;
    const unsigned iterations=argc>2?unsigned(std::strtoul(argv[2],nullptr,10)):200000;
    double checksum=0.;
    for(unsigned k=0;k<iterations;++k) {
        if(mode==0){
            if(!filter.process(input.data(),output.data(),128))return 2;
            checksum+=output[k%128];
        } else {
            // State depends on every call: do not benchmark constant products
            // that an inlined portable loop could hoist out of this workload.
            if(!rt::multiplyF32<backend>(first.data(),second.data(),first.data(),128))return 2;
            checksum+=first[k%128];
        }
    }
    std::printf("blocks=%u checksum=%.17g\n",iterations,checksum);
    return std::isfinite(checksum)?0:1;
}
