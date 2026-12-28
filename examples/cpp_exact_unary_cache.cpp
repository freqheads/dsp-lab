// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_exact_unary_cache.hpp>
#include <cmath>
#include <iostream>
int main(){
 dsp_lab::runtime::ExactUnaryCache<double> ratio;
 auto transform=[](double semitonesOver12)noexcept->double{return std::exp2(semitonesOver12);};
 ratio.reset();
 const double first=ratio.evaluate(.5,transform),held=ratio.evaluate(.5,transform);
 if(first!=held||!ratio.hasValue())return 1;
 ratio.invalidate(); // Also required when function/context/FP environment changes.
 if(ratio.hasValue())return 2;
 std::cout<<first<<'\n';
}
