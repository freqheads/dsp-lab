// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_binary_scale_product.hpp>
#include <cstdint>
#include <cstdio>
#include <cstring>
int main(){
    dsp_lab::runtime::PreparedBinaryScaleProduct<double> plan;
    const double period=678.46153846153845,start=4096.125;
    if(!plan.prepare(period,2048))return 1;
    double product=0.;
    if(!plan.tryProduct(117,product))return 2;
    const double result=start+product;
    const double reference=start+period*117./2048.;
    std::uint64_t a=0,b=0;std::memcpy(&a,&result,sizeof(a));std::memcpy(&b,&reference,sizeof(b));
    if(a!=b)return 3;
    const auto oldFactor=plan.factor();
    if(plan.prepare(period,3)||!plan.prepared()||plan.factor()!=oldFactor)return 4;
    plan.reset();if(plan.tryProduct(0,product))return 5;
    std::puts("Prepared binary scale product matches literal; no CPU claim");
}
