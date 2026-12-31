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
 std::printf("PASS architecture-only accumulator56 arithmetic/status reference admitted_scenarios=%llu rejected_wide_MAC=%llu exact_checks=%llu max_error=0\n",(unsigned long long)(458752-rejectedWideMac),(unsigned long long)rejectedWideMac,(unsigned long long)checks);
}
