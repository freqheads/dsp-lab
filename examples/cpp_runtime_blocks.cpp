// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_blocks.hpp>
#include <array>
#include <cstdio>
int main() {
    namespace rt = dsp_lab::runtime;
#if defined(DSP_LAB_HAS_CMSIS_NEON) && DSP_LAB_HAS_CMSIS_NEON
    rt::BiquadCascadeF64<3, rt::BlockBackend::cmsisNeon, rt::TransposedArithmetic::fused> filter;
#else
    rt::BiquadCascadeF64<3> filter;
#endif
    for (std::size_t stage=0; stage<3; ++stage)
        filter.setCoefficients(stage, {.25,.5,.25,-.3,.2});
    std::array<double,128> input{}, output{};
    input[0]=1.;
    // Tiny callbacks work immediately, without waiting for an internal block.
    if (!filter.process(input.data(), output.data(), 1) ||
        !filter.process(input.data()+1, output.data()+1, input.size()-1)) return 1;
    std::printf("latency=%d samples; first=%.9g\n", filter.latencySamples(), output[0]);
}
