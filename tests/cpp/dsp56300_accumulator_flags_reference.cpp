// SPDX-License-Identifier: MIT
// Optional architecture-only reference qualification; no device firmware/data.
#include <dsp_lab/runtime_accumulator_flags.hpp>
#include "dsp56kEmu/dsp.h"
#include <array>
#include <cstdio>
#include <random>
namespace rt=dsp_lab::runtime;using namespace dsp56k;
int main(){
 DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value&0xffffffu));};const auto reg=[&](EReg r){TReg24 value;dsp.readReg(r,value);return unsigned(value.var);};
 constexpr std::uint64_t mask=0xffffffffffffffULL;std::mt19937_64 rng(0x56300cc56);
 const std::array<std::uint64_t,14> edges{{0,1,mask,mask-1,0x7fffffffffffff,0x80000000000000,0x7ffffffffffffe,0x80000000000001,0x7fffffffffff,0x800000000000,0xff800000000000,0x1000000,0xffffff,0x400000000000}};
 const std::array<unsigned,7> operations{{0x200010,0x200014,0x200003,0x200032,0x200022,0x2000d0,0x2000d2}};std::uint64_t checks=0,rejectedWideMac=0;
 for(unsigned op=0;op<operations.size();++op)for(unsigned test=0;test<65536;++test){
  const auto bits=test%2?edges[(test/2)%edges.size()]:rng()&mask,operand=test%3?edges[(test/3)%edges.size()]:rng()&mask;
  const auto first=std::int32_t(rng()%0x1000000)-0x800000,second=std::int32_t(rng()%0x1000000)-0x800000;
  const unsigned modes=std::array<unsigned,3>{{0,0x400,0x800}}[(test/7)%3],status=unsigned(rng()&0xe803ffu)|modes;
  const rt::Dsp56300Accumulator56 input{bits,status};std::optional<rt::Dsp56300Accumulator56> wanted;
  switch(op){case 0:wanted=rt::addDsp56300Accumulator56(input,operand);break;case 1:wanted=rt::subtractDsp56300Accumulator56(input,operand);break;case 2:wanted=rt::testDsp56300Accumulator56(input);break;case 3:wanted=rt::shiftLeftDsp56300Accumulator56(input,test%56);break;case 4:wanted=rt::shiftRightDsp56300Accumulator56(input,test%56);break;default:wanted=rt::multiplyDsp56300Fractional24(input,first,second,op==6);break;}
  if(!wanted){if(op!=6)return 2;++rejectedWideMac;continue;}
  wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 3;TReg5 actualSC;if(!dsp.readReg(Reg_SC,actualSC)||actualSC.var!=0)return 3;dsp.writeReg(Reg_A,TReg56(bits));dsp.writeReg(Reg_B,TReg56(operand));wr(Reg_X0,unsigned(first));wr(Reg_Y0,unsigned(second));wr(Reg_SR,status);if(reg(Reg_SR)!=status){std::fprintf(stderr,"entry status changed\n");return 2;}dsp.memWriteP(0x1800,op==3?0x0c1d00|((test%56)<<1):op==4?0x0c1c00|((test%56)<<1):operations[op]);dsp.setPC(0x1800);dsp.execInterpreter();if(!dsp.readReg(Reg_SC,actualSC)||actualSC.var!=0)return 3;TReg56 out;dsp.readReg(Reg_A,out);const auto actualBits=std::uint64_t(out.var)&mask,actualStatus=std::uint64_t(reg(Reg_SR));checks+=2;
  if(op==2){const auto classified=rt::classifyDsp56300Accumulator56(bits,std::array<rt::Dsp56300Scaling,3>{{rt::Dsp56300Scaling::none,rt::Dsp56300Scaling::down,rt::Dsp56300Scaling::up}}[(test/7)%3]);if(!classified||classified->negative!=bool(actualStatus&8u)||classified->zero!=bool(actualStatus&4u)||classified->unnormalized!=bool(actualStatus&16u)||classified->extension!=bool(actualStatus&32u))return 4;checks+=4;}
  if(actualBits!=wanted->accumulator||actualStatus!=wanted->status){std::fprintf(stderr,"mismatch op=%u test=%u in=%llx operand=%llx SR=%x wanted=%llx/%x actual=%llx/%llx\n",op,test,(unsigned long long)bits,(unsigned long long)operand,status,(unsigned long long)wanted->accumulator,wanted->status,(unsigned long long)actualBits,(unsigned long long)actualStatus);return 1;}
 }
 // Separate RNG preserves every pre-existing arithmetic/status fixture above.
 std::mt19937_64 variableRng(0x56300a51);std::uint64_t variableChecks=0,largeCounts=0;
 const std::array<unsigned,8> upperWords{{0,1,0x1ffff,0x20000,0x3fffe,0x3ffff,0x15555,0x2aaaa}};
 for(unsigned test=0;test<262144;++test){
  const unsigned count=test%64,upper=(test/64)%2?upperWords[(test/64)%upperWords.size()]:unsigned(variableRng())&0x3ffffu,countWord=(upper<<6)|count;
  const auto bits=(test/64)%2?edges[(test/128)%edges.size()]:variableRng()&mask;
  const unsigned status=unsigned(variableRng()&0xe803ffu)|std::array<unsigned,3>{{0,0x400,0x800}}[(test/7)%3];
  const auto wanted=rt::shiftLeftDsp56300AccumulatorVariable56(bits,countWord);if(!wanted)return 5;
  largeCounts+=count>=56;
  for(unsigned form=0;form<2;++form){
   if(!dsp.writeReg(Reg_SP,TReg24(0))||!dsp.writeReg(Reg_SC,TReg5(0))||!dsp.writeReg(Reg_A,TReg56(bits))||!dsp.writeReg(Reg_Y1,TReg24(countWord))||!dsp.writeReg(Reg_SR,TReg24(status)))return 6;
   TReg56 entry;TReg5 sc;if(!dsp.readReg(Reg_A,entry)||std::uint64_t(entry.var)!=bits||!dsp.readReg(Reg_SC,sc)||sc.var!=0||reg(Reg_Y1)!=countWord||reg(Reg_SR)!=status)return 6;
   dsp.memWriteP(0x1800,form?0x0c1d00|(count<<1):0x0c1e4e);dsp.setPC(0x1800);dsp.execInterpreter();
   TReg56 out;if(!dsp.readReg(Reg_A,out)||!dsp.readReg(Reg_SC,sc)||sc.var!=0||dsp.getPC().var!=0x1801)return 6;
   const auto actual=std::uint64_t(out.var)&mask;const unsigned sr=reg(Reg_SR);const bool negative=sr&8u,overflow=sr&2u;variableChecks+=4;
   if(actual!=wanted->accumulator||negative!=wanted->negative||overflow!=wanted->overflow||(negative!=overflow)!=(wanted->negative!=wanted->overflow)){
    std::fprintf(stderr,"variable ASL mismatch test=%u form=%u countWord=%x in=%llx wanted=%llx/N%uV%u actual=%llx/SR%x\n",test,form,countWord,(unsigned long long)bits,(unsigned long long)wanted->accumulator,unsigned(wanted->negative),unsigned(wanted->overflow),(unsigned long long)actual,sr);return 7;
   }
  }
 }
 // Independent ASR stream and single literal register-count instruction.
 std::mt19937_64 rightRng(0x56300a58);std::uint64_t rightChecks=0,rightLargeCounts=0;
 for(unsigned test=0;test<262144;++test){
  const unsigned count=test%64,upper=test&64?upperWords[(test/64)%upperWords.size()]:unsigned(rightRng())&0x3ffffu,countWord=(upper<<6)|count;
  const auto bits=test&64?edges[(test/128)%edges.size()]:rightRng()&mask,other=rightRng()&mask;
  const unsigned status=unsigned(rightRng()&0xe803ffu)|std::array<unsigned,3>{{0,0x400,0x800}}[(test/7)%3];
  const auto wanted=rt::shiftRightDsp56300AccumulatorVariable56(bits,countWord);if(!wanted)return 8;
  if(!dsp.writeReg(Reg_SP,TReg24(0))||!dsp.writeReg(Reg_SC,TReg5(0))||!dsp.writeReg(Reg_A,TReg56(bits))||!dsp.writeReg(Reg_B,TReg56(other))||!dsp.writeReg(Reg_X0,TReg24(countWord))||!dsp.writeReg(Reg_SR,TReg24(status)))return 9;
  TReg56 entry;TReg5 sc;if(!dsp.readReg(Reg_A,entry)||std::uint64_t(entry.var)!=bits||!dsp.readReg(Reg_SC,sc)||sc.var!=0||reg(Reg_X0)!=countWord||reg(Reg_SR)!=status)return 9;
  dsp.memWriteP(0x1800,0x0c1e68);dsp.setPC(0x1800);dsp.execInterpreter();
  TReg56 out,b;if(!dsp.readReg(Reg_A,out)||!dsp.readReg(Reg_B,b)||!dsp.readReg(Reg_SC,sc)||sc.var!=0||reg(Reg_SP)!=0||dsp.getPC().var!=0x1801||dsp.getCurrentInstructionPC()!=0x1800||reg(Reg_X0)!=countWord||std::uint64_t(b.var)!=other)return 9;
  ++rightChecks;rightLargeCounts+=count>=55;
  if((std::uint64_t(out.var)&mask)!=*wanted){std::fprintf(stderr,"variable ASR mismatch test=%u countWord=%x in=%llx wanted=%llx actual=%llx\n",test,countWord,(unsigned long long)bits,(unsigned long long)*wanted,(unsigned long long)(std::uint64_t(out.var)&mask));return 10;}
 }
 std::printf("PASS architecture-only accumulator56 arithmetic/status reference admitted_scenarios=%llu rejected_wide_MAC=%llu exact_checks=%llu variable_scenarios=262144 variable_instruction_cases=524288 variable_exact_checks=%llu variable_count56_63=%llu right_scenarios=262144 right_instruction_cases=262144 right_exact_checks=%llu right_count55_63=%llu max_error=0\n",(unsigned long long)(458752-rejectedWideMac),(unsigned long long)rejectedWideMac,(unsigned long long)checks,(unsigned long long)variableChecks,(unsigned long long)largeCounts,(unsigned long long)rightChecks,(unsigned long long)rightLargeCounts);
}
