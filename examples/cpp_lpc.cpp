// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_lpc.hpp>
#include <array>
#include <cmath>
#include <cstdio>
int main(){
    namespace rt=dsp_lab::runtime;
    std::array<double,512> past{};
    for(std::size_t i=0;i<past.size();++i)past[i]=.1*std::sin(.11*i)+.03*std::cos(.31*i);
    rt::LpcModel model;
    if(!rt::analyzeLpc(past.data(),past.size(),12,1e-4,.995,model))return 1;
    rt::LpcInverse inverse;rt::WarpedAllPole synthesis;
    double maximum=0;
    for(int i=512;i<2512;++i){
        const double current=.1*std::sin(.11*i)+.03*std::cos(.31*i);
        double excitation=0,restored=0;
        if(!inverse.process(current,model,excitation)||!synthesis.process(excitation,model,0.,restored))return 2;
        maximum=std::max(maximum,std::abs(restored-current));
    }
    if(maximum>1e-9)return 3;
    std::printf("LPC order %zu; zero-warp reconstruction maximum error %.3g\n",model.order,maximum);
}
