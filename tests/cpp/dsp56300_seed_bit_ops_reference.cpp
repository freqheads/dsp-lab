// SPDX-License-Identifier: MIT
// Pure synthetic instruction witness; no firmware, plugin or audio input.
#include <dsp_lab/runtime_accumulator_logic.hpp>
#include <dsp_lab/runtime_word_bits.hpp>
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/debuggerinterface.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
using namespace dsp56k;namespace r=dsp_lab::runtime;
using A=r::Dsp56300Accumulator56;
struct Observer:DebuggerInterface{
 bool armed=false;unsigned ops=0,reads=0,writes=0;
 explicit Observer(DSP&d):DebuggerInterface(d){d.setDebugger(this);}~Observer()override{dsp().setDebugger(nullptr);}
 void onExec(unsigned)override{if(armed)++ops;}
 void onMemoryRead(EMemArea a,TWord)override{if(armed&&a!=MemArea_P)++reads;}
 void onMemoryWrite(EMemArea,TWord,TWord)override{if(armed)++writes;}
};
int main(){
 static_assert(!g_useJIT&&DSP56300_DEBUGGER==1,"genuine observed interpreter required");
 DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);Observer observer(dsp);
 const auto put=[&](EReg reg,unsigned value){if(!dsp.writeReg(reg,TReg24(value)))std::abort();};
 const auto get=[&](EReg reg){TReg24 value;if(!dsp.readReg(reg,value))std::abort();return unsigned(value.var);};
 constexpr std::array<const char*,3>names{{"ROL1","NOT","BCHG"}};
 const auto opcode=[](unsigned op,unsigned target,unsigned bit){return op==0?(target?0x20003f:0x200037):op==1?(target?0x20001f:0x200017):((target?0x0bcd40:0x0bcc40)|bit);};
 for(unsigned op=0;op<3;++op)for(unsigned target=0;target<2;++target)for(unsigned bit=0;bit<(op==2?24u:1u);++bit){const auto code=opcode(op,target,bit);dsp.memWriteP(0x1800,code);std::string text;const auto words=dsp.disassembler().disassemble(text,code,0,0,0,0x1800);const bool destination=op==2?text.find(target?"b1":"a1")!=std::string::npos:!text.empty()&&text.back()==(target?'b':'a');if(words!=1||dsp.getOpcodeCycles(0x1800)!=(op==2?2u:1u)||text.find(op==0?"rol":op==1?"not":"bchg")==std::string::npos||!destination){std::fprintf(stderr,"opcode auth op=%u target=%u bit=%u code=%x words=%u cycles=%u text=%s\n",op,target,bit,code,unsigned(words),unsigned(dsp.getOpcodeCycles(0x1800)),text.c_str());return 2;}
  std::printf("OPCODE %s target=%c bit=%u code=%06x words=1 cycles=%u %s\n",names[op],target?'B':'A',bit,code,op==2?2:1,text.c_str());
 }
 std::mt19937_64 random(0x92269b17ULL);std::array<std::pair<EReg,unsigned>,30>context{};unsigned index=0;
 for(unsigned i=0;i<8;++i){context[index++]={EReg(Reg_R0+i),unsigned(random())&0xffffff};context[index++]={EReg(Reg_N0+i),unsigned(random())&0xffffff};context[index++]={EReg(Reg_M0+i),i&1?0xffffffu:0x1fu};}
 for(EReg reg:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1,Reg_LA,Reg_LC})context[index++]={reg,unsigned(random())&0xffffff};context[28].second=0x13000;
 for(const auto&v:context)put(v.first,v.second);
 std::array<std::uint64_t,16>slots{};for(unsigned i=0;i<16;++i){put(Reg_SP,i);put(Reg_SSH,unsigned(random())&0xffffff);put(Reg_SSL,unsigned(random())&0xffffff);slots[i]=std::uint64_t(dsp.readRegs().ss[i].var);}
 constexpr std::array<unsigned,16>words{{0,1,2,3,0x100,0x200,0x3fffff,0x400000,0x7fffff,0x800000,0x800001,0xaaaaaa,0x555555,0xfffffd,0xfffffe,0xffffff}};
 std::array<std::uint64_t,3>cases{};std::uint64_t checks=0;
 for(unsigned op=0;op<3;++op)for(unsigned mode=0;mode<3;++mode)for(unsigned rm=0;rm<2;++rm)for(unsigned target=0;target<2;++target)for(unsigned test=0;test<8192;++test){
  auto raw=random()&0xffffffffffffffULL;if(test%2)raw=(raw/0x1000000000000ULL)*0x1000000000000ULL+std::uint64_t(words[(test/2)%words.size()])*0x1000000ULL+raw%0x1000000ULL;
  const unsigned status=(unsigned(random())&0xffffffu&~0x324cffu)|std::array<unsigned,3>{{0,0x400,0x800}}[mode]|(rm?0x200000u:0u)|(test&255);
  const unsigned bit=(test/256)%24;const A input{raw,status};const auto middle=(raw/0x1000000ULL)%0x1000000ULL;
  std::uint64_t word=middle;unsigned expectedStatus=status;
  if(op==0){word=(middle*2+status%2)%0x1000000ULL;expectedStatus=(status/16)*16+(middle>=0x800000?1:0)+(word>=0x800000?8:0)+(word==0?4:0);}
  else if(op==1){word=0xffffffULL-middle;expectedStatus=(status/16)*16+status%2+(word>=0x800000?8:0)+(word==0?4:0);}
  else{const auto power=std::uint64_t(1)<<bit;const bool old=(middle/power)%2;word=old?middle-power:middle+power;expectedStatus=(status/2)*2+unsigned(old);}
  const auto expected=raw-middle*0x1000000ULL+word*0x1000000ULL;
  if(op<2){const auto v=op==0?r::rotateLeftOneDsp56300Accumulator24(input):r::notDsp56300Accumulator24(input);if(!v||v->accumulator!=expected||v->status!=expectedStatus)return 3;}
  else{const auto v=r::changeDsp56300Word24Bit({unsigned(middle),status},bit);if(!v||v->word!=word||v->status!=expectedStatus)return 3;}
  const auto peer=random()&0xffffffffffffffULL;put(Reg_SP,(test/2)%16);if(!dsp.writeReg(Reg_SC,TReg5((test/32)%32))||!dsp.writeReg(Reg_A,TReg56(target?peer:raw))||!dsp.writeReg(Reg_B,TReg56(target?raw:peer)))return 3;put(Reg_SR,status);dsp.memWriteP(0x1800,opcode(op,target,bit));dsp.setPC(0x1800);
  const auto epoch=dsp.getInstructionCounter(),cycles=dsp.getCycles();const auto oldOps=observer.ops;observer.armed=true;dsp.execInterpreter();observer.armed=false;
  TReg56 actual,untouched;TReg5 count;if(!dsp.readReg(target?Reg_B:Reg_A,actual)||!dsp.readReg(target?Reg_A:Reg_B,untouched)||!dsp.readReg(Reg_SC,count))return 3;
  if(std::uint64_t(actual.var)!=expected||get(Reg_SR)!=expectedStatus||std::uint64_t(untouched.var)!=peer||get(Reg_SP)!=(test/2)%16||unsigned(count.var)!=(test/32)%32||unsigned(dsp.getPC().var)!=0x1801||dsp.getInstructionCounter()!=epoch+1||dsp.getCycles()!=cycles+(op==2?2:1)||observer.ops!=oldOps+1||observer.reads||observer.writes){std::fprintf(stderr,"mismatch op=%s mode=%u rm=%u target=%u test=%u bit=%u input=%llx/%x expected=%llx/%x actual=%llx/%x\n",names[op],mode,rm,target,test,bit,(unsigned long long)raw,status,(unsigned long long)expected,expectedStatus,(unsigned long long)actual.var,get(Reg_SR));return 1;}
  for(const auto&v:context){++checks;if(get(v.first)!=v.second)return 4;}for(unsigned i=0;i<16;++i){++checks;if(std::uint64_t(dsp.readRegs().ss[i].var)!=slots[i])return 4;}++cases[op];
 }
 std::printf("PASS synthetic_seed_bit_ops ROL=%llu NOT=%llu BCHG=%llu exactContextChecks=%llu fullRaw56/fullSR/peer/context30/raw16/SP_SC/clock/noDataIO=1 scaling012/RM01/allCCR/all24BCHGbits=1 originalModelOnly=1 noVendorOrHardwareClaim=1\n",(unsigned long long)cases[0],(unsigned long long)cases[1],(unsigned long long)cases[2],(unsigned long long)checks);
}
