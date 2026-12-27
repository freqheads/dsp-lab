// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_bounded_hypot.hpp>
#include <cfenv>
#include <iostream>
int main(){
 // Establish and retain the caller's masked-trap IEEE RNE environment before
 // processing. The explicit tag is a promise, not a mode query or setter.
 if(std::fegetround()!=FE_TONEAREST)return 2;
 namespace ex=dsp_lab::runtime::experimental;
 const auto accepted=ex::boundedNormalHypot(3.,4.,ex::HypotRnePolicy{});
 const auto quiet=ex::boundedNormalHypot(0x1p-60,0.,ex::HypotRnePolicy{});
 std::cout<<accepted.value<<' '<<accepted.fastUsed<<'\n';
 return accepted.value==5.&&accepted.fastUsed&&!quiet.fastUsed?0:1;
}
