// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_logic.hpp>
#include <dsp_lab/runtime_word_bits.hpp>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <random>
static bool forbidAllocation=false;
void*operator new(std::size_t n){if(forbidAllocation)std::abort();if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void*operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}
#if defined(__cpp_sized_deallocation)
void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#endif
namespace r=dsp_lab::runtime;using A=r::Dsp56300Accumulator56;
int main(){
 static_assert(noexcept(r::rotateLeftOneDsp56300Accumulator24(A{})));
 static_assert(noexcept(r::notDsp56300Accumulator24(A{})));
 static_assert(noexcept(r::changeDsp56300Word24Bit({0,0},0)));
 struct Literal{A in,rol,inv;};
 constexpr std::array<Literal,4>literal{{
  {{0xababcdef012345ULL,0x8880ff},{0xab579bdf012345ULL,0x8880f1},{0xab543210012345ULL,0x8880f1}},
  {{0x80000000000001ULL,0x31},{0x80000001000001ULL,0x30},{0x80ffffff000001ULL,0x39}},
  {{0x00800000000000ULL,0x75},{0x00000001000000ULL,0x71},{0x007fffff000000ULL,0x71}},
  {{0xffffffffabcdefULL,0xff},{0xffffffffabcdefULL,0xf9},{0xff000000abcdefULL,0xf5}}
 }};
 for(const auto&v:literal){auto x=r::rotateLeftOneDsp56300Accumulator24(v.in),y=r::notDsp56300Accumulator24(v.in);assert(x&&y&&x->accumulator==v.rol.accumulator&&x->status==v.rol.status&&y->accumulator==v.inv.accumulator&&y->status==v.inv.status);}
 constexpr std::array<unsigned,16>words{{0,1,2,3,0x100,0x200,0x3fffff,0x400000,0x7fffff,0x800000,0x800001,0xaaaaaa,0x555555,0xfffffd,0xfffffe,0xffffff}};
 std::mt19937_64 random(0x92269b17ULL);std::uint64_t cases=0,bitCases=0;
 forbidAllocation=true;
 for(unsigned mode:std::array<unsigned,3>{{0,0x400,0x800}})
 for(unsigned rm:std::array<unsigned,2>{{0,0x200000}})
 for(unsigned ccr=0;ccr<256;++ccr)
 for(unsigned word:words){
  const A actual{(random()&0xff000000ffffffULL)+std::uint64_t(word)*0x1000000ULL,mode|rm|0x888000|ccr};const auto copy=actual;
  const auto rol=r::rotateLeftOneDsp56300Accumulator24(actual),inv=r::notDsp56300Accumulator24(actual);assert(rol&&inv);
  const auto before=(actual.accumulator/0x1000000ULL)%0x1000000ULL;
  const auto rotateWord=(before*2+actual.status%2)%0x1000000ULL,notWord=0xffffffULL-before;
  const auto outside=actual.accumulator-before*0x1000000ULL;
  assert(rol->accumulator==outside+rotateWord*0x1000000ULL&&inv->accumulator==outside+notWord*0x1000000ULL);
  assert(rol->status==(actual.status/16)*16+(before>=0x800000?1:0)+(rotateWord>=0x800000?8:0)+(rotateWord==0?4:0));
  assert(inv->status==(actual.status/16)*16+actual.status%2+(notWord>=0x800000?8:0)+(notWord==0?4:0));
  assert(actual.accumulator==copy.accumulator&&actual.status==copy.status);
  const auto twice=r::notDsp56300Accumulator24(*inv);assert(twice&&twice->accumulator==actual.accumulator);
  auto cycle=actual;for(unsigned i=0;i<25;++i){const auto next=r::rotateLeftOneDsp56300Accumulator24(cycle);assert(next);cycle=*next;}assert(cycle.accumulator==actual.accumulator&&(cycle.status&1)==(actual.status&1));
  ++cases;
 }
 for(unsigned bit=0;bit<24;++bit)for(unsigned ccr=0;ccr<256;++ccr)
 for(unsigned upper:std::array<unsigned,2>{{0,0xffff00}})
 for(unsigned word:words){
  const r::Dsp56300Word24 actual{word,upper|ccr};const auto x=r::changeDsp56300Word24Bit(actual,bit);assert(x);
  const auto power=std::uint32_t(1)<<bit;const bool old=(word/power)%2;
  assert(x->word==(old?word-power:word+power));assert(x->status==(actual.status/2)*2+unsigned(old));
  const auto y=r::changeDsp56300Word24Bit(*x,bit);assert(y&&y->word==word&&(y->status&1)==unsigned(!old));++bitCases;
 }
 for(A bad:std::array<A,6>{{{0x100000000000000ULL,0},{0,0x1000000},{0,0x4000},{0,0x20000},{0,0x100000},{0,0xc00}}}){assert(!r::rotateLeftOneDsp56300Accumulator24(bad));assert(!r::notDsp56300Accumulator24(bad));}
 assert(!r::changeDsp56300Word24Bit({0x1000000,0},0));assert(!r::changeDsp56300Word24Bit({0,0x1000000},0));for(unsigned bit:std::array<unsigned,4>{{24,31,32,0xffffffff}})assert(!r::changeDsp56300Word24Bit({0,0},bit));
 forbidAllocation=false;std::printf("PASS seed bit operations accumulatorCases=%llu wordCases=%llu literal4/fullCCR/scaling012/RM01/extensionFractionPreserved/CinCout/rotate25/notInvolution/changeTwice/invalid/noAllocation=1\n",(unsigned long long)cases,(unsigned long long)bitCases);
}
