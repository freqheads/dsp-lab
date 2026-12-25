// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_prepared_fft_bank.hpp>
#include <array>
#include <cstdio>

int main(){
    using Bank=dsp_lab::runtime::PreparedRadix2FFTBank<64,8192,double>;
    Bank bank;
    std::array<Bank::Complex,8192> values{};
    if(!bank.prepare(8192))return 1; // All eight ordinary plans, outside processing.
    values[0]={.5,-.25};
    if(!bank.forward(values,1024)||!bank.inverse(values.data(),values.size(),1024))return 2;
    const auto counts=bank.statistics();
    // Size order64,128,256,512,1024,2048,4096,8192: index4 is the actual N1024 child.
    std::printf("prepared_plans=%zu runs_N1024=%llu rejected_calls=%llu\n",bank.preparedPlanCount(),
        static_cast<unsigned long long>(counts.runsBySize[4]),static_cast<unsigned long long>(counts.rejectedCalls));
    return bank.preparedPlanCount()==8&&counts.runsBySize[4]==2&&counts.rejectedCalls==0?0:3;
}
