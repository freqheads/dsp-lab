// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_lpc.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
int main(){
    namespace rt=dsp_lab::runtime;
    std::array<double,512> past{};
    for(std::size_t i=0;i<past.size();++i)past[i]=.1*std::sin(.11*i)+.03*std::cos(.31*i);
    rt::LpcModel model;
    if(!rt::analyzeLpc(past.data(),past.size(),12,1e-4,.995,model))return 1;
    std::array<double,25> rawNewestFirst{};
    for(std::size_t k=0;k<rawNewestFirst.size();++k)rawNewestFirst[k]=past[past.size()-1-k];
    double currentModelResidual=0;
    if(!rt::evaluateLpcInverse(rawNewestFirst.data(),model.order+1,model,currentModelResidual))return 4;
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
    constexpr double alpha=.4;
    constexpr std::size_t stride=rt::LpcModel::maxOrder+1;
    std::array<double,512*stride> rows{};
    std::array<double,stride> basis{};
    rt::AllpassDelayBasis analysisBasis;
    // Here raw past samples are unwindowed, with fresh zero prehistory.
    for(std::size_t i=0;i<past.size();++i){
        if(!analysisBasis.process(past[i],alpha,basis))return 5;
        std::copy(basis.begin(),basis.end(),rows.begin()+i*stride);
    }
    rt::LpcModel warpedModel;
    if(!rt::analyzeLpcBasis(rows.data(),past.size(),stride,12,.01,.995,warpedModel))return 6;
    rt::AllpassDelayBasis liveBasis;rt::WarpedAllPole warpedSynthesis;
    double warpedMaximum=0;
    for(int i=512;i<2512;++i){
        const double current=.1*std::sin(.11*i)+.03*std::cos(.31*i);
        double excitation=0,restored=0;
        if(!liveBasis.process(current,alpha,basis)||
           !rt::evaluateLpcBasis(basis.data(),warpedModel.order+1,warpedModel,excitation)||
           !warpedSynthesis.process(excitation,warpedModel,alpha,restored))return 7;
        warpedMaximum=std::max(warpedMaximum,std::abs(restored-current));
    }
    if(warpedMaximum>1e-9)return 8;
    std::printf("Supplied-basis LPC order %zu; matching-warp reconstruction maximum error %.3g\n",warpedModel.order,warpedMaximum);
}
