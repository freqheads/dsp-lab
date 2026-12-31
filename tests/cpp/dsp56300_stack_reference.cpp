// SPDX-License-Identifier: MIT
// Architecture-only runtime stack differential; no device firmware.
#include "dsp56kEmu/dsp.h"
#include <dsp_lab/runtime_stack.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
using namespace dsp56k;
static_assert(!g_useJIT,"Use a matching interpreter-only build");
using Snapshot=dsp_lab::runtime::Dsp56300Stack16;namespace rt=dsp_lab::runtime;
static bool same(const Snapshot&a,const Snapshot&b){return a.slots==b.slots&&a.pointer==b.pointer&&a.count==b.count&&a.status==b.status;}
int main(){
 DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto wr=[&](EReg r,unsigned value){return dsp.writeReg(r,TReg24(value));};
 const auto reg=[&](EReg r){TReg24 value;if(!dsp.readReg(r,value))std::abort();return unsigned(value.var);};
 const auto capture=[&](){Snapshot s{};for(unsigned i=0;i<16;++i)s.slots[i]=std::uint64_t(dsp.readRegs().ss[i].var)&0xffffffffffffULL;s.pointer=reg(Reg_SP);TReg5 count;if(!dsp.readReg(Reg_SC,count))std::abort();s.count=unsigned(count.var);s.status=reg(Reg_SR);return s;};
 constexpr std::array<unsigned,7>opcodes{{0x0452bc,0x05d53c,0x0452bd,0x05d53d,0x0bf080,0x00000c,0x000004}};
 const std::array<const char*,7>names{{"ssh-pop","ssh-push","ssl-read","ssl-write","call-pair","pc-pop","pc-sr-pop"}};
 std::mt19937_64 rng(0x5630016);std::uint64_t cases=0,checks=0,skipped=0;
 for(unsigned op=0;op<opcodes.size();++op)for(unsigned pointer=0;pointer<32;++pointer)for(unsigned count=0;count<32;++count)for(unsigned test=0;test<8;++test){
  const unsigned index=pointer&15u;const bool popping=op==0||op==5||op==6,pushing=op==1||op==4;
  // This upstream interpreter asserts on slot-index wrap; the bounded witness
  // also excludes count under/overflow rather than inventing its width policy.
  if((popping&&(!index||!count))||(pushing&&(index==15||count==31))){++skipped;continue;}
  for(unsigned i=0;i<16;++i){const unsigned pc=unsigned(rng())&0xffffffu;unsigned ssl=unsigned(rng())&0xffffffu;if(op==6&&i==index)ssl&=0xe803ffu;if(!wr(Reg_SP,i)||!wr(Reg_SSH,pc)||!wr(Reg_SSL,ssl))return 2;}
  const unsigned status=unsigned(rng())&0xe803ffu,input=unsigned(rng())&0xffffffu;
  if(!wr(Reg_SP,pointer)||!dsp.writeReg(Reg_SC,TReg5(count))||!wr(Reg_SR,status)||!wr(Reg_R2,0x654321)||!wr(Reg_R5,0x1a00)||!wr(Reg_M5,0xffffff))return 2;
  memory.set(MemArea_X,0x1a00,input);dsp.memWriteP(0x1800,opcodes[op]);dsp.memWriteP(0x1801,0x1900);dsp.setPC(0x1800);
  const auto before=capture();if(before.pointer!=pointer||before.count!=count||before.status!=status)return 3;auto wanted=before;unsigned value=0,wantedPC=0x1801;
  if(!rt::validDsp56300Stack16(before)||rt::peekDsp56300Ssh24(before)!=reg(Reg_SSH)||rt::peekDsp56300Ssl24(before)!=reg(Reg_SSL))return 4;
  if(op==0||op==5||op==6){const auto result=op==0?rt::popDsp56300Ssh24(before):op==5?rt::popDsp56300Pc24(before):rt::popDsp56300PcSr24(before);if(!result)return 4;wanted=result->state;value=result->value;if(op!=0)wantedPC=value;}
  if(op==1||op==4){const auto result=op==1?rt::pushDsp56300Ssh24(before,input):rt::pushDsp56300PcSr24(before,0x1802);if(!result)return 4;wanted=*result;if(op==4)wantedPC=0x1900;}
  if(op==2){const auto result=rt::peekDsp56300Ssl24(before);if(!result)return 4;value=*result;}
  if(op==3){const auto result=rt::writeDsp56300Ssl24(before,input);if(!result)return 4;wanted=*result;}
  const auto epoch=dsp.getInstructionCounter();dsp.execInterpreter();const auto actual=capture();checks+=19;
  if(dsp.getInstructionCounter()!=epoch+1||dsp.getCurrentInstructionPC()!=0x1800||unsigned(dsp.getPC().var)!=wantedPC||!same(actual,wanted)||(op==0||op==2?reg(Reg_R2)!=value:false)||(op==1||op==3?reg(Reg_R5)!=0x19ff:false)){
   std::fprintf(stderr,"stack witness mismatch op=%s SP=%u SC=%u test=%u wanted=%u/%u/SR%x actual=%u/%u/SR%x PC=%x\n",names[op],pointer,count,test,wanted.pointer,wanted.count,wanted.status,actual.pointer,actual.count,actual.status,unsigned(dsp.getPC().var));return 1;
  }
  ++cases;
 }
 std::printf("PASS architecture-only stack runtime admitted=%llu unqualified_wrap_count=%llu exact_checks=%llu packed_slots=16 SP_SC_independent=1 actual_currentSR=1 rawSSH_preserves_SSL=1 call_writes_currentSR=1\n",(unsigned long long)cases,(unsigned long long)skipped,(unsigned long long)checks);
}
