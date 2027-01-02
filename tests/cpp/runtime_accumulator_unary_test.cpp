// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
static bool forbidAllocation=false;
void* operator new(std::size_t n){if(forbidAllocation)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}
void operator delete[](void*p)noexcept{std::free(p);}
#if defined(__cpp_sized_deallocation)
void operator delete(void*p,std::size_t)noexcept{std::free(p);}
void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#endif
namespace rt=dsp_lab::runtime;
using Value=rt::Dsp56300Accumulator56;
constexpr std::uint64_t mask=0xffffffffffffffULL,sign=0x80000000000000ULL;
// Independent unsigned two's-complement and explicit bit-field classification;
// no runtime arithmetic, classifier or unary implementation is used as oracle.
Value expected(Value input,bool absolute){
 const bool negative=(input.accumulator&sign)!=0;
 const bool negate=!absolute||negative;
 const auto bits=negate?((~input.accumulator+1)&mask):input.accumulator;
 const auto extension=bits>>47,leading=(bits>>46)&3u;
 const bool overflow=negate&&input.accumulator==sign;
 const unsigned fields=(bits==0?4u:0u)|((bits&sign)?8u:0u)|((leading==0||leading==3)?16u:0u)|((extension!=0&&extension!=0x1ff)?32u:0u)|(overflow?0x42u:0u);
 return {bits,(input.status&~0x3eu)|fields};
}
bool same(Value a,Value b){return a.accumulator==b.accumulator&&a.status==b.status;}
int main(){
 static_assert(noexcept(rt::negateDsp56300Accumulator56(Value{})));
 static_assert(noexcept(rt::absoluteDsp56300Accumulator56(Value{})));
 forbidAllocation=true;std::uint64_t cases=0;
 const auto check=[&](Value input){const auto before=input;const auto n=rt::negateDsp56300Accumulator56(input),a=rt::absoluteDsp56300Accumulator56(input);if(!n||!a||!same(*n,expected(input,false))||!same(*a,expected(input,true))||!same(input,before))std::abort();cases+=2;};
 const std::array<std::uint64_t,16>edges{{0,1,2,mask,mask-1,sign,sign+1,sign-1,sign-2,0x7fffffffffffULL,0x800000000000ULL,0xff800000000000ULL,0x400000000000ULL,0xffc00000000000ULL,0x1000000,0xffffff}};
 constexpr unsigned admittedStatusMask=0xedb3ffu;
 std::array<unsigned,11>highBits{};unsigned highCount=0;
 for(unsigned bit=8;bit<24;++bit)if(admittedStatusMask&(1u<<bit))highBits[highCount++]=bit;
 if(highCount!=11)return 4;
 for(const auto bits:edges)for(unsigned ccr=0;ccr<256;++ccr)for(unsigned upper=0;upper<2048;++upper){
  unsigned high=0;for(unsigned j=0;j<highCount;++j)if(upper&(1u<<j))high|=1u<<highBits[j];
  check({bits,high|ccr});
 }
 std::mt19937_64 rng(0x56300a85099ULL);
 for(unsigned i=0;i<262144;++i)check({rng()&mask,unsigned(rng())&admittedStatusMask});
 // LF belongs to the caller's DO execution, not to this pure arithmetic API.
 for(unsigned ccr=0;ccr<256;++ccr){const Value input{mask,0x8000u|ccr};const auto n=rt::negateDsp56300Accumulator56(input),a=rt::absoluteDsp56300Accumulator56(input);if(!n||!a||!(n->status&0x8000u)||!(a->status&0x8000u))return 5;}
 for(unsigned bit=0;bit<32;++bit)if(!((std::uint32_t{1}<<bit)&admittedStatusMask)){
  const Value input{sign,std::uint32_t{1}<<bit},before=input;
  if(rt::negateDsp56300Accumulator56(input)||rt::absoluteDsp56300Accumulator56(input)||!same(input,before))return 1;
 }
 for(const auto bad:std::array<std::uint64_t,3>{{mask+1,0x1000000000000000ULL,~std::uint64_t{0}}})if(rt::negateDsp56300Accumulator56({bad,0})||rt::absoluteDsp56300Accumulator56({bad,0}))return 2;
 const auto minimum=rt::absoluteDsp56300Accumulator56({sign,0x301});
 if(!minimum||minimum->accumulator!=sign||minimum->status!=0x37b)return 3;
 forbidAllocation=false;
 std::printf("PASS ordinary unscaled accumulator56 NEG/ABS cases=%llu zeroAllocations=1\n",static_cast<unsigned long long>(cases));
}
