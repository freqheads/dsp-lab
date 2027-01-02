// SPDX-License-Identifier: MIT
// Manual-defined V/L plus independent raw56 data witness; the original
// interpreter is characterized separately and is not a hardware overflow oracle.
#include "dsp56kEmu/dsp.h"
#include <dsp_lab/runtime_accumulator_rounding.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <random>
using namespace dsp56k;
static_assert(!g_useJIT,"matching interpreter required");
int main(){
 DefaultMemoryValidator validator;PeripheralsNop px,py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto wr=[&](EReg id,unsigned value){if(!dsp.writeReg(id,TReg24(value)))std::abort();};
 const auto reg=[&](EReg id){TReg24 value;if(!dsp.readReg(id,value))std::abort();return unsigned(value.var);};
 constexpr std::uint64_t mask56=0xffffffffffffffULL,sign56=0x80000000000000ULL;
 std::mt19937_64 rng(0x56300a0dULL);std::uint64_t cases=0,checks=0,apiChecks=0,rawWraps=0,ties=0,manualVDisagreements=0,manualLDisagreements=0;
 for(unsigned mode=0;mode<3;++mode)for(unsigned rm=0;rm<2;++rm)for(unsigned test=0;test<65536;++test){
  const unsigned shift=mode==0?24:mode==1?25:23,scaling=mode==0?0:mode==1?0x400:0x800;
  const std::uint64_t quantum=std::uint64_t(1)<<shift,half=quantum/2;
  const std::array<std::uint64_t,20>edges{{0,1,mask56,mask56-1,sign56-1,sign56,sign56+1,sign56-half-1,sign56-half,sign56-half+1,half-1,half,half+1,quantum+half-1,quantum+half,quantum+half+1,mask56-half,mask56-half+1,(sign56+half)&mask56,(mask56-quantum-half+1)&mask56}};
  const auto bits=test&1?edges[(test/2)%edges.size()]:rng()&mask56;
  // Actual incoming full SR; retained flags, compatibility/loop/cache/priority
  // bits vary independently. Unsupported arithmetic modes remain clear.
  const unsigned status=(unsigned(rng())&0xffffffu&~0x324c00u)|scaling|(rm?0x200000u:0u);
  const auto signedBits=bits&sign56?-1-std::int64_t(mask56^bits):std::int64_t(bits);
  auto quotient=signedBits/std::int64_t(quantum);auto remainder=signedBits%std::int64_t(quantum);if(remainder<0){--quotient;remainder+=std::int64_t(quantum);}
  const bool tie=std::uint64_t(remainder)==half;ties+=tie;
  if(std::uint64_t(remainder)>half||(tie&&(rm||(quotient%2)!=0)))++quotient;
  const auto mathematical=quotient*std::int64_t(quantum);const auto expected=std::uint64_t(mathematical)&mask56;rawWraps+=mathematical>=std::int64_t(sign56);
  const unsigned boundary=mode==0?47:mode==1?48:46;const auto integerMask=mask56&~((std::uint64_t(1)<<boundary)-1),integer=expected&integerMask;
  const bool extension=integer!=0&&integer!=integerMask,unnormalized=((expected>>boundary)&1u)==((expected>>(boundary-1))&1u);
  const unsigned expectedStatus=(status&~0x3eu)|(expected==0?4u:0u)|(expected&sign56?8u:0u)|(unnormalized?16u:0u)|(extension?32u:0u);
  const bool mathematicalOverflow=mathematical>=std::int64_t(sign56);
  const auto manualStatus=expectedStatus|(mathematicalOverflow?0x42u:0u);
  const dsp_lab::runtime::Dsp56300Accumulator56 input{bits,status};const auto before=input;const auto wanted=dsp_lab::runtime::roundDsp56300Accumulator56(input);apiChecks+=4;
  if(!wanted||wanted->accumulator!=expected||wanted->status!=manualStatus||input.accumulator!=before.accumulator||input.status!=before.status){std::fprintf(stderr,"native RND API mismatch test=%u mode=%u rm=%u\n",test,mode,rm);return 3;}
  for(unsigned target=0;target<2;++target){
   const auto other=rng()&mask56;wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0))||!dsp.writeReg(Reg_A,TReg56(target?other:bits))||!dsp.writeReg(Reg_B,TReg56(target?bits:other)))return 2;
   wr(Reg_SR,status);if(reg(Reg_SR)!=status){std::fprintf(stderr,"incoming full SR was not retained\n");return 2;}
   dsp.memWriteP(0x1800,target?0x200019:0x200011);dsp.setPC(0x1800);const auto epoch=dsp.getInstructionCounter();dsp.execInterpreter();
   TReg56 actual,untouched;TReg5 count;if(!dsp.readReg(target?Reg_B:Reg_A,actual)||!dsp.readReg(target?Reg_A:Reg_B,untouched)||!dsp.readReg(Reg_SC,count))return 2;
   checks+=8;++cases;
   const auto actualStatus=reg(Reg_SR);const auto disputed=wanted->status^actualStatus;
   if(disputed&~0x42u){std::fprintf(stderr,"Unexpected manual/model disagreement outside V/L\n");return 4;}
   manualVDisagreements+=bool(disputed&2u);manualLDisagreements+=bool(disputed&0x40u);
   if(bool(disputed&2u)!=mathematicalOverflow||bool(disputed&0x40u)!=(mathematicalOverflow&&!(status&0x40u))){std::fprintf(stderr,"Missing/extra manual/model overflow witness\n");return 4;}
   if((std::uint64_t(actual.var)&mask56)!=expected||reg(Reg_SR)!=expectedStatus||std::uint64_t(untouched.var)!=other||count.var!=0||reg(Reg_SP)!=0||unsigned(dsp.getPC().var)!=0x1801||dsp.getCurrentInstructionPC()!=0x1800||dsp.getInstructionCounter()!=epoch+1){
    std::fprintf(stderr,"RND mismatch mode=%u rm=%u target=%u test=%u input=%llx SR=%x expected=%llx/%x actual=%llx/%x\n",mode,rm,target,test,(unsigned long long)bits,status,(unsigned long long)expected,expectedStatus,(unsigned long long)actual.var,reg(Reg_SR));return 1;
   }
  }
 }
 if(manualVDisagreements!=2*rawWraps||!manualLDisagreements||manualLDisagreements>manualVDisagreements)return 4;
 std::printf("DISPUTE manual_original_V_disagreements=%llu manual_original_L_disagreements=%llu original_V_clear_historical=1 manual_V_L_required=1 physical_hardware_unexecuted=1\n",(unsigned long long)manualVDisagreements,(unsigned long long)manualLDisagreements);
 std::printf("PASS manual_specification_RND runtime cases=%llu exact_checks=%llu native_api_checks=%llu mathematical_positive_wraps=%llu exact_ties=%llu raw56/fullSR/scaling012/RM01/bothAccumulators/unchangedPeer=1\n",(unsigned long long)cases,(unsigned long long)checks,(unsigned long long)apiChecks,(unsigned long long)rawWraps,(unsigned long long)ties);
}
