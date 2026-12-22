#include <dsp_lab/runtime_fir.hpp>
#include <dsp_lab/benchmark.hpp>
#ifdef DSP_LAB_TEST_CMSIS
#include <dsp_lab/runtime_cmsis_fir.hpp>
#endif
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>
static void check(bool value,const char* message){if(!value)throw std::runtime_error(message);}
static std::vector<double> oracle(const std::vector<double>& input,const std::vector<double>& coeffs,unsigned stride) {
    std::vector<double> out;
    for(std::size_t n=0;n<input.size();n+=stride) {
        double value=0;
        for(std::size_t k=0;k<coeffs.size();++k)value+=(k<=n?input[n-k]:0.)*coeffs[k];
        out.push_back(value);
    }
    return out;
}
template<class K> void contracts(bool exact) {
    for(unsigned stride:{1u,2u,4u,8u})for(std::size_t taps:{1u,2u,3u,33u,65u,129u,257u}) {
        std::vector<double> input(1024),coeffs(taps),out(1024/stride),split(out.size());
        for(std::size_t i=0;i<input.size();++i)input[i]=double((i*12347u+17u)%65521u)/32760.5-1.;
        for(std::size_t k=0;k<taps;++k)coeffs[k]=double(int((k*331u)%127)-63)/(128.1+double(k));;
        const auto expected=oracle(input,coeffs,stride);
        K filter;filter.configure(coeffs,1024,stride);
        check(filter.process(input.data(),out.data(),input.size()),"full FIR failed");
        if(exact)check(std::memcmp(expected.data(),out.data(),out.size()*sizeof(double))==0,"newest-first arithmetic changed");
        for(std::size_t i=0;i<out.size();++i)check(std::abs(out[i]-expected[i])<=2e-12,"FIR numeric error");
        filter.reset();std::size_t cursor=0;
        for(std::size_t block:{1u,3u,37u,128u,511u,344u}) {
            std::size_t count=std::min(block*stride,input.size()-cursor);
            check(filter.process(input.data()+cursor,split.data()+cursor/stride,count),"split FIR failed");cursor+=count;
            if(cursor==input.size())break;
        }
        check(cursor==input.size() && std::memcmp(out.data(),split.data(),out.size()*sizeof(double))==0,"FIR block splitting changed output");
        filter.reset();filter.configure(coeffs,8*stride,stride);
        check(filter.process(input.data(),split.data(),8*stride),"small FIR failed");
        filter.reserve(1024);
        check(filter.process(input.data()+8*stride,split.data()+8,input.size()-8*stride),"grown FIR failed");
        check(std::memcmp(out.data(),split.data(),out.size()*sizeof(double))==0,"reserve reset history");
        filter.reset();auto inPlace=input;
        check(filter.process(inPlace.data(),inPlace.data(),inPlace.size()),"in-place FIR failed");
        check(std::memcmp(out.data(),inPlace.data(),out.size()*sizeof(double))==0,"in-place FIR changed output");
        check(filter.process(nullptr,nullptr,0),"empty FIR failed");
        check(!filter.process(input.data(),out.data(),1025),"oversize FIR accepted");
        if(stride>1)check(!filter.process(input.data(),out.data(),1),"nonmultiple stride accepted");
    }
    K impulse;impulse.configure({.25,.5,-.125},8,2);
    const double x[]{1,0,0,0,0,0,0,0};double y[4]{};
    check(impulse.process(x,y,8),"impulse FIR failed");
    check(y[0]==.25 && y[1]==-.125 && y[2]==0 && y[3]==0,"decimation phase or coefficient reversal wrong");
    dsp_lab::runtime::PolyphaseFirF64<K> up;up.configure({1,2,3,4,5},2,4);
    const double step[]{1,0,0,0};double interpolated[8]{};
    check(up.process(step,interpolated,4),"polyphase FIR failed");
    for(int i=0;i<8;++i)check(interpolated[i]==(i<5?i+1:0),"polyphase phase order wrong");
    check(!up.process(interpolated,interpolated,4),"polyphase overlap accepted");
}
int main(){try {
    contracts<dsp_lab::runtime::FirF64>(true);
#ifdef DSP_LAB_TEST_CMSIS
    contracts<dsp_lab::runtime::CmsisFirF64>(false);
#endif
    for(const auto& bad:std::vector<std::array<unsigned,3>>{{0,128,1},{3,0,1},{3,128,0},{3,128,3},{3,128,256}}){
        bool failed=false;try{dsp_lab::runtime::FirF64 f;f.configure(std::vector<double>(bad[0],1),bad[1],bad[2]);}catch(const std::invalid_argument&){failed=true;}
        check(failed,"invalid FIR dimensions accepted");
    }
    std::size_t calls=0;const auto t=dsp_lab::benchmark::measure([&]{++calls;},2,5,4);
    check(calls==22 && t.minimumNanoseconds<=t.medianNanoseconds && t.medianNanoseconds<=t.maximumNanoseconds,"benchmark accounting wrong");
    std::cout<<"PASS FIR phase/order, exact reference, block splitting, history growth, reset, in-place, bounds and benchmark contracts\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
