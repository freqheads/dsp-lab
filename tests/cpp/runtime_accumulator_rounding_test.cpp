// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_rounding.hpp>
#include <array>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <random>
#include <type_traits>
static bool forbidAllocation=false;
void* operator new(std::size_t size){if(forbidAllocation)std::abort();if(auto*p=std::malloc(size?size:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}
#if defined(__cpp_sized_deallocation)
void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#endif
namespace rt=dsp_lab::runtime;using Value=rt::Dsp56300Accumulator56;
static bool same(Value x,Value y){return x.accumulator==y.accumulator&&x.status==y.status;}
int main(){
 static_assert(noexcept(rt::roundDsp56300Accumulator56(Value{})));static_assert(std::is_trivially_copyable_v<Value>);
 constexpr std::uint64_t mask=0xffffffffffffffULL,sign=0x80000000000000ULL;
 std::mt19937_64 rng(0xa0d56300ULL);unsigned cases=0;forbidAllocation=true;
 for(unsigned mode=0;mode<3;++mode)for(unsigned rm=0;rm<2;++rm)for(unsigned test=0;test<8192;++test){
  const unsigned discarded=mode==0?24:mode==1?25:23,scaling=mode==0?0:mode==1?0x400:0x800,boundary=mode==0?47:mode==1?48:46;
  const auto quantum=std::uint64_t(1)<<discarded,half=quantum/2;
  const std::array<std::uint64_t,16>edges{{0,1,mask,sign,sign-1,sign-half,sign-half-1,sign-half+1,half-1,half,half+1,quantum+half,mask-half,mask-half+1,mask-quantum-half+1,sign+half}};
  Value input{test&1?edges[(test/2)%edges.size()]:rng()&mask,(unsigned(rng())&0xffffffu&~0x324c00u)|scaling|(rm?0x200000u:0u)};const auto original=input;
  const auto signedBits=input.accumulator&sign?-1-std::int64_t(mask^input.accumulator):std::int64_t(input.accumulator);
  auto q=signedBits/std::int64_t(quantum),rem=signedBits%std::int64_t(quantum);if(rem<0){--q;rem+=std::int64_t(quantum);}if(std::uint64_t(rem)>half||(std::uint64_t(rem)==half&&(rm||q%2)))++q;
  const auto mathematical=q*std::int64_t(quantum);const bool overflow=mathematical>=std::int64_t(sign);
  const auto wanted=std::uint64_t(mathematical)&mask,integerMask=mask&~((std::uint64_t(1)<<boundary)-1),integer=wanted&integerMask;
  const unsigned flags=(wanted==0?4u:0u)|(wanted&sign?8u:0u)|(((wanted>>boundary)&1u)==((wanted>>(boundary-1))&1u)?16u:0u)|(integer!=0&&integer!=integerMask?32u:0u);
  const auto result=rt::roundDsp56300Accumulator56(input);assert(result&&result->accumulator==wanted&&result->status==((input.status&~0x3eu)|flags|(overflow?0x42u:0u))&&same(input,original));
  assert(!(result->accumulator&(quantum-1))&&(result->status&0xffff81u)==(input.status&0xffff81u)&&(!(input.status&0x40u)||(result->status&0x40u)));const auto again=rt::roundDsp56300Accumulator56(*result);assert(again&&again->accumulator==result->accumulator&&again->status==(result->status&~2u));++cases;
 }
 for(const auto input:std::array<Value,8>{{{std::uint64_t(1)<<56,0},{0,0x1000000},{0,0xc00},{0,0x20000},{0,0x4000},{0,0x100000},{mask+1,0x300},{mask,0xffffff}}}){const auto original=input;assert(!rt::roundDsp56300Accumulator56(input)&&same(input,original));++cases;}
 const auto zero=rt::roundDsp56300Accumulator56({0,0});assert(zero&&zero->accumulator==0&&zero->status==0x14);++cases;
 forbidAllocation=false;std::cout<<"PASS raw56 accumulator rounding contracts cases="<<cases<<" actualSR/RM/scaling/ties/rawWrap/manualVL/dataIdempotence/transientV/copy/noallocation/noexcept/unchangedReject=1\n";
}
