// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
namespace rt=dsp_lab::runtime;using State=rt::Dsp56300Accumulator56;
constexpr std::uint64_t mask=0xffffffffffffffULL;
static void check(bool value,const char*name){if(!value){std::fprintf(stderr,"FAIL %s\n",name);std::exit(1);}}
static std::int64_t signed56(std::uint64_t v){return v<0x80000000000000ULL?std::int64_t(v):-std::int64_t(mask-v)-1;}
// Independent range classification; no production detail functions are used.
static unsigned flags(unsigned previous,std::uint64_t bits,bool carry,bool overflow,bool writeCarry){
 const int scale=int((previous/1024)%2)-int((previous/2048)%2);const auto value=signed56(bits),limit=std::int64_t{1}<<(47+scale);const auto pair=(bits/(std::uint64_t{1}<<(46+scale)))%4;
 unsigned out=(previous&~0x3eu)|(bits?0:4u)|(value<0?8u:0)|(pair==0||pair==3?16u:0)|(value < -limit || value>=limit?32u:0)|(overflow?0x42u:0);if(writeCarry)out=(out&~1u)|unsigned(carry);return out;
}
static void variableLeftStatus(){
 std::uint64_t cases=0;
 const auto verify=[&](std::uint64_t bits,unsigned status,unsigned control){
  const State input{bits,status};const auto actual=rt::shiftLeftDsp56300AccumulatorVariableWithStatus56(input,control);
  const unsigned count=control%64u;auto expected=bits;bool carry=false,overflow=false;
  // Full-width hardware carry holds after the56th shift. Compute the expected
  // data/flags independently using one-bit arithmetic, not production helpers.
  const unsigned steps=count<56?count:56;
  for(unsigned n=0;n<steps;++n){const bool sign=signed56(expected)<0;carry=sign;expected=(expected*2)&mask;overflow|=(signed56(expected)<0)!=sign;}
  check(actual&&actual->accumulator==expected&&actual->status==flags(status,expected,carry,overflow,true),"variable ASL actual status/all64 counts");
  check(input.accumulator==bits&&input.status==status,"variable ASL unchanged input");
  if(count<56){const auto bounded=rt::shiftLeftDsp56300Accumulator56(input,count);check(bounded&&actual->accumulator==bounded->accumulator&&actual->status==bounded->status,"variable ASL old bounded preservation");}
  ++cases;
 };
 for(auto bits:std::array<std::uint64_t,7>{{0,1,mask,mask-1,0x80000000000000ULL,0x7fffffffffffffULL,0x55555555555555ULL}})
  for(unsigned count=0;count<64;++count)
   for(unsigned upper:std::array<unsigned,6>{{0,1,0x1ffff,0x20000,0x3fffe,0x3ffff}})
    for(unsigned scale:{0u,0x400u,0x800u})
     for(unsigned background:{0u,1u,0x40u,0x41u,0x80u,0x81u,0xc0u,0xc1u})verify(bits,scale|background,(upper<<6)|count);
 std::mt19937_64 random(0x61736c7374617475ULL);
 for(unsigned i=0;i<32768;++i){const auto bits=random()&mask;const unsigned status=(unsigned(random())&0xe983ffu)|((i%3)<<10),control=unsigned(random())&0xffffffu;verify(bits,status,control);}
 for(unsigned status:{0xc00u,0x4000u,0x20000u,0x100000u,0x1000000u})
  check(!rt::shiftLeftDsp56300AccumulatorVariableWithStatus56({0,status},63),"variable ASL unsupported actual modes/status");
 check(!rt::shiftLeftDsp56300AccumulatorVariableWithStatus56({mask+1,0},0)&&!rt::shiftLeftDsp56300AccumulatorVariableWithStatus56({0,0},0x1000000u),"variable ASL invalid raw widths");
 const auto wide=rt::shiftLeftDsp56300AccumulatorVariableWithStatus56({1,0x80},0xfffff8);
 check(wide&&wide->accumulator==0&&wide->status==0xd7,"variable ASL full-width carry/overflow/stickyS");
 std::printf("PASS variable ASL actual status cases=%llu\n",static_cast<unsigned long long>(cases));
}
int main(){
 variableLeftStatus();
 auto r=rt::addDsp56300Accumulator56({mask,0},1);check(r&&r->accumulator==0&&r->status==0x15,"negative plus one carry/zero");r=rt::addDsp56300Accumulator56({0x7fffffffffffff,0},1);check(r&&r->accumulator==0x80000000000000&&r->status==0x7a,"signed overflow and sticky limit");r=rt::subtractDsp56300Accumulator56({0,0},1);check(r&&r->accumulator==mask&&r->status==0x19,"borrow and sign");r=rt::testDsp56300Accumulator56({0,0xff});check(r&&r->status==0xd5,"test preserves C/L/S, clears V");r=rt::shiftLeftDsp56300Accumulator56({0x80000000000000,0},1);check(r&&r->accumulator==0&&r->status==0x57,"left shift sign loss");r=rt::shiftRightDsp56300Accumulator56({mask,0},1);check(r&&r->accumulator==mask&&r->status==0x19,"right negative floor/carry");
 std::mt19937_64 rng(0x56300cc56),variableRng(0x56300a51);for(unsigned test=0;test<262144;++test){const auto a=rng()&mask,b=rng()&mask;const unsigned status=unsigned(rng()&0xe803ffu)|std::array<unsigned,3>{{0,0x400,0x800}}[test%3];const State input{a,status};
  const auto classified=rt::classifyDsp56300Accumulator56(a,std::array<rt::Dsp56300Scaling,3>{{rt::Dsp56300Scaling::none,rt::Dsp56300Scaling::down,rt::Dsp56300Scaling::up}}[test%3]);check(classified&&((classified->zero?4u:0u)|(classified->negative?8u:0u)|(classified->unnormalized?16u:0u)|(classified->extension?32u:0u))==(flags(status,a,false,false,false)&0x3cu),"pure classification independent of unrelated status bits");
  const auto low=(a&0xfffffff)+(b&0xfffffff),high=(a>>28)+(b>>28)+(low>>28),bits=((high&0xfffffff)<<28)|(low&0xfffffff);const auto sum=signed56(a)+signed56(b);const bool overflow=sum<-(std::int64_t{1}<<55)||sum>=(std::int64_t{1}<<55);r=rt::addDsp56300Accumulator56(input,b);check(r&&r->accumulator==bits&&r->status==flags(status,bits,high>0xfffffff,overflow,true),"random independent limb add");
  const auto difference=signed56(a)-signed56(b);const bool subOverflow=difference<-(std::int64_t{1}<<55)||difference>=(std::int64_t{1}<<55);r=rt::subtractDsp56300Accumulator56(input,b);check(r&&r->accumulator==(std::uint64_t(difference)&mask)&&r->status==flags(status,r->accumulator,b>a,subOverflow,true),"random subtract");
  const unsigned rawCount=unsigned(variableRng())&0xffffffu,variableCount=rawCount&63u;auto shifted=a;bool variableOverflow=false;for(unsigned n=0;n<variableCount;++n){const bool sign=shifted>=0x80000000000000ULL;shifted=(shifted*2)&mask;variableOverflow|=(shifted>=0x80000000000000ULL)!=sign;}const auto variable=rt::shiftLeftDsp56300AccumulatorVariable56(a,rawCount);check(variable&&variable->accumulator==shifted&&variable->negative==(signed56(shifted)<0)&&variable->overflow==variableOverflow,"pure variable shift full control word/repeated sign transitions");
  const unsigned count=test%56;auto left=a,right=a;bool carryLeft=false,carryRight=false,shiftOverflow=false;for(unsigned n=0;n<count;++n){const bool sign=left>=0x80000000000000ULL;carryLeft=sign;left=(left*2)&mask;shiftOverflow|=(left>=0x80000000000000ULL)!=sign;carryRight=right%2!=0;right=right/2+(right>=0x80000000000000ULL?0x80000000000000ULL:0);}r=rt::shiftLeftDsp56300Accumulator56(input,count);check(r&&r->accumulator==left&&r->status==flags(status,left,carryLeft,shiftOverflow,true),"all-count repeated left shift");r=rt::shiftRightDsp56300Accumulator56(input,count);check(r&&r->accumulator==right&&r->status==flags(status,right,carryRight,false,true),"all-count repeated signed floor shift");
  const auto first=std::int32_t(rng()%0x1000000)-0x800000,second=std::int32_t(rng()%0x1000000)-0x800000;const auto product=2*std::int64_t(first)*second+signed56(a);r=rt::multiplyDsp56300Fractional24(input,first,second,true);const bool fits=product>=-(std::int64_t{1}<<55)&&product<(std::int64_t{1}<<55);check(bool(r)==fits&&(!r||(r->accumulator==(std::uint64_t(product)&mask)&&r->status==flags(status,r->accumulator,false,false,false))),"bounded fractional MAC");
 }
 check(!rt::classifyDsp56300Accumulator56(mask+1,rt::Dsp56300Scaling::none)&&!rt::classifyDsp56300Accumulator56(0,static_cast<rt::Dsp56300Scaling>(3)),"classification malformed inputs");
 for(unsigned bad:{0xc00u,0x4000u,0x20000u,0x100000u,0x1000000u})check(!rt::testDsp56300Accumulator56({0,bad}),"unsupported actual modes/status");check(!rt::addDsp56300Accumulator56({mask+1,0},0)&&!rt::addDsp56300Accumulator56({0,0},mask+1),"invalid raw width");check(!rt::shiftLeftDsp56300Accumulator56({0,0},56)&&!rt::shiftRightDsp56300Accumulator56({0,0},56),"bounded shifts");check(!rt::multiplyDsp56300Fractional24({0,0},8388608,0,false),"invalid signed24");check(!rt::multiplyDsp56300Fractional24({0x7fffffffffffff,0},1,1,true),"wide MAC rejected rather than guessed flags");
 for(unsigned count=0;count<64;++count)for(auto bits:std::array<std::uint64_t,7>{{0,1,mask,mask-1,0x80000000000000ULL,0x7fffffffffffffULL,0x55555555555555ULL}})for(unsigned upper:std::array<unsigned,6>{{0,1,0x1ffff,0x20000,0x3fffe,0x3ffff}}){auto wanted=bits;bool overflow=false;for(unsigned n=0;n<count;++n){const bool sign=wanted>=0x80000000000000ULL;wanted=(wanted*2)&mask;overflow|=(wanted>=0x80000000000000ULL)!=sign;}const auto pure=rt::shiftLeftDsp56300AccumulatorVariable56(bits,(upper<<6)|count);check(pure&&pure->accumulator==wanted&&pure->negative==(signed56(wanted)<0)&&pure->overflow==overflow,"all64 counts/edge control upper bits");}
 check(!rt::shiftLeftDsp56300AccumulatorVariable56(mask+1,0)&&!rt::shiftLeftDsp56300AccumulatorVariable56(0,0x1000000u),"variable shift invalid widths");
 // Independent repeated signed division leaves prior fixture RNG untouched.
 std::mt19937_64 rightRng(0x56300a58);
 for(unsigned test=0;test<262144;++test){const auto bits=rightRng()&mask;const unsigned count=test%64,control=(unsigned(rightRng())&0xffffc0u)|count;auto wanted=signed56(bits);for(unsigned n=0;n<count;++n)wanted=wanted/2-(wanted<0&&wanted%2!=0?1:0);const auto pure=rt::shiftRightDsp56300AccumulatorVariable56(bits,control);check(pure&&*pure==(std::uint64_t(wanted)&mask),"pure variable ASR independent negative floor");}
 for(unsigned count=0;count<64;++count)for(auto bits:std::array<std::uint64_t,9>{{0,1,mask,mask-1,mask-2,0x80000000000000ULL,0x7fffffffffffffULL,0x55555555555555ULL,0xaaaaaaaaaaaaaaULL}})for(unsigned upper:std::array<unsigned,6>{{0,1,0x1ffff,0x20000,0x3fffe,0x3ffff}}){auto wanted=signed56(bits);for(unsigned n=0;n<count;++n)wanted=wanted/2-(wanted<0&&wanted%2!=0?1:0);const auto pure=rt::shiftRightDsp56300AccumulatorVariable56(bits,(upper<<6)|count);check(pure&&*pure==(std::uint64_t(wanted)&mask),"pure variable ASR all64 counts/edge upper aliases");}
 check(!rt::shiftRightDsp56300AccumulatorVariable56(mask+1,0)&&!rt::shiftRightDsp56300AccumulatorVariable56(0,0x1000000u)&&!rt::shiftRightDsp56300AccumulatorVariable56(~std::uint64_t{0},~std::uint32_t{0}),"pure ASR invalid raw widths");
 static_assert(noexcept(rt::shiftRightDsp56300AccumulatorVariable56(0,0)),"pure ASR is noexcept");
 std::puts("PASS accumulator56 arithmetic/status, sticky flags, scaling, bounded MAC and malformed inputs");
}
