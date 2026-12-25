// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_finite_prepared_fft.hpp>
#include <array>
#include <cstdio>

int main() {
    using Plan=dsp_lab::runtime::FinitePreparedRadix2FFT<2048,double>;
    Plan plan;
    std::array<Plan::Complex,2048> values{};
    if(!plan.prepare(2048))return 1; // Setup only, while processing is stopped.
    values[0]={.5,-.25};
    if(!plan.forward(values.data(),values.size(),8))return 2;
    if(!plan.inverse(values.data(),values.size(),8))return 3;
    const auto counts=plan.statistics();
    std::printf("finite_runs=%llu fallback_runs=%llu rejected_calls=%llu\n",
        static_cast<unsigned long long>(counts.finiteRuns),
        static_cast<unsigned long long>(counts.fallbackRuns),
        static_cast<unsigned long long>(counts.rejectedCalls));
    return counts.finiteRuns==2&&counts.fallbackRuns==0&&counts.rejectedCalls==0?0:4;
}
