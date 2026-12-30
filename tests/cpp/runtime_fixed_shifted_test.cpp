// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_fixed_filters.hpp>
#include <cstdlib>
#include <iostream>
#include <utility>
namespace rt=dsp_lab::runtime;
using C=rt::FixedSecondOrder24Q22Coefficients;
using S=rt::FixedSecondOrder24Q22State;
static_assert(noexcept(rt::fixedSecondOrder24Q22ShiftedFeedforward<5>(0,C{},std::declval<S&>())));
template<unsigned Shift>
static std::int32_t step(bool floor,std::int32_t x,const C& c,S& s) {
    return floor?rt::fixedSecondOrder24Q22ShiftedFeedforward<Shift,rt::FixedFilterRounding::floor>(x,c,s)
                :rt::fixedSecondOrder24Q22ShiftedFeedforward<Shift,rt::FixedFilterRounding::nearestEven>(x,c,s);
}
int main() {
    // Shift applies to every feedforward tap, with feedback deliberately unscaled.
    S history{2,-3,4,-5};
    if(step<5>(false,1,{65536,32768,-16384,1048576,-524288},history)!=3)std::abort();
    if(history.input1!=1||history.input2!=2||history.output1!=3||history.output2!=4)std::abort();
    history.reset();
    if(step<5>(true,-1,{65536,0,0,0,0},history)!=-1)std::abort();
    history.reset();
    if(step<5>(false,-1,{65536,0,0,0,0},history)!=0)std::abort();
    unsigned shift;bool floor;C c;S s;std::int32_t x;
    while(std::cin>>shift>>floor>>c.b0>>c.b1>>c.b2>>c.f1>>c.f2>>x>>s.input1>>s.input2>>s.output1>>s.output2) {
        std::int32_t y=0;
        switch(shift){case 0:y=step<0>(floor,x,c,s);break;case 1:y=step<1>(floor,x,c,s);break;case 5:y=step<5>(floor,x,c,s);break;case 12:y=step<12>(floor,x,c,s);break;default:return 2;}
        std::cout<<y<<' '<<s.input1<<' '<<s.input2<<' '<<s.output1<<' '<<s.output2<<'\n';
    }
    return std::cin.eof()?0:1;
}
