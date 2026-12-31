// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_stack.hpp>
#include <iostream>
int main(){
 // Explicit synthetic snapshot. A real consumer supplies all actual slots,
 // numerical SP/SC and current SR; none is inferred from stack depth or mode.
 dsp_lab::runtime::Dsp56300Stack16 input{};
 for(unsigned i=0;i<16;++i)input.slots[i]=(std::uint64_t(0x100+i)<<24u)|(0x200+i);
 input.pointer=1;input.count=1;input.status=0xabcdef;
 const auto raw=dsp_lab::runtime::pushDsp56300Ssh24(input,0x123456);
 const auto call=dsp_lab::runtime::pushDsp56300PcSr24(input,0x123456);
 if(!raw||!call)return 1;
 std::cout<<std::hex<<*dsp_lab::runtime::peekDsp56300Ssl24(*raw)<<' '<<*dsp_lab::runtime::peekDsp56300Ssl24(*call)<<'\n';
}
