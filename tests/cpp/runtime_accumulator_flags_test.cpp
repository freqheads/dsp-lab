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
int main(){
 auto r=rt::addDsp56300Accumulator56({mask,0},1);check(r&&r->accumulator==0&&r->status==0x15,"negative plus one carry/zero");r=rt::addDsp56300Accumulator56({0x7fffffffffffff,0},1);check(r&&r->accumulator==0x80000000000000&&r->status==0x7a,"signed overflow and sticky limit");r=rt::subtractDsp56300Accumulator56({0,0},1);check(r&&r->accumulator==mask&&r->status==0x19,"borrow and sign");r=rt::testDsp56300Accumulator56({0,0xff});check(r&&r->status==0xd5,"test preserves C/L/S, clears V");r=rt::shiftLeftDsp56300Accumulator56({0x80000000000000,0},1);check(r&&r->accumulator==0&&r->status==0x57,"left shift sign loss");r=rt::shiftRightDsp56300Accumulator56({mask,0},1);check(r&&r->accumulator==mask&&r->status==0x19,"right negative floor/carry");
 std::mt19937_64 rng(0x56300cc56);for(unsigned test=0;test<262144;++test){const auto a=rng()&mask,b=rng()&mask;const unsigned status=unsigned(rng()&0xe803ffu)|std::array<unsigned,3>{{0,0x400,0x800}}[test%3];const State input{a,status};
  const auto classified=rt::classifyDsp56300Accumulator56(a,std::array<rt::Dsp56300Scaling,3>{{rt::Dsp56300Scaling::none,rt::Dsp56300Scaling::down,rt::Dsp56300Scaling::up}}[test%3]);check(classified&&((classified->zero?4u:0u)|(classified->negative?8u:0u)|(classified->unnormalized?16u:0u)|(classified->extension?32u:0u))==(flags(status,a,false,false,false)&0x3cu),"pure classification independent of unrelated status bits");
  const auto low=(a&0xfffffff)+(b&0xfffffff),high=(a>>28)+(b>>28)+(low>>28),bits=((high&0xfffffff)<<28)|(low&0xfffffff);const auto sum=signed56(a)+signed56(b);const bool overflow=sum<-(std::int64_t{1}<<55)||sum>=(std::int64_t{1}<<55);r=rt::addDsp56300Accumulator56(input,b);check(r&&r->accumulator==bits&&r->status==flags(status,bits,high>0xfffffff,overflow,true),"random independent limb add");
  const auto difference=signed56(a)-signed56(b);const bool subOverflow=difference<-(std::int64_t{1}<<55)||difference>=(std::int64_t{1}<<55);r=rt::subtractDsp56300Accumulator56(input,b);check(r&&r->accumulator==(std::uint64_t(difference)&mask)&&r->status==flags(status,r->accumulator,b>a,subOverflow,true),"random subtract");
  const unsigned count=test%56;auto left=a,right=a;bool carryLeft=false,carryRight=false,shiftOverflow=false;for(unsigned n=0;n<count;++n){const bool sign=left>=0x80000000000000ULL;carryLeft=sign;left=(left*2)&mask;shiftOverflow|=(left>=0x80000000000000ULL)!=sign;carryRight=right%2!=0;right=right/2+(right>=0x80000000000000ULL?0x80000000000000ULL:0);}r=rt::shiftLeftDsp56300Accumulator56(input,count);check(r&&r->accumulator==left&&r->status==flags(status,left,carryLeft,shiftOverflow,true),"all-count repeated left shift");r=rt::shiftRightDsp56300Accumulator56(input,count);check(r&&r->accumulator==right&&r->status==flags(status,right,carryRight,false,true),"all-count repeated signed floor shift");
  const auto first=std::int32_t(rng()%0x1000000)-0x800000,second=std::int32_t(rng()%0x1000000)-0x800000;const auto product=2*std::int64_t(first)*second+signed56(a);r=rt::multiplyDsp56300Fractional24(input,first,second,true);const bool fits=product>=-(std::int64_t{1}<<55)&&product<(std::int64_t{1}<<55);check(bool(r)==fits&&(!r||(r->accumulator==(std::uint64_t(product)&mask)&&r->status==flags(status,r->accumulator,false,false,false))),"bounded fractional MAC");
 }
 check(!rt::classifyDsp56300Accumulator56(mask+1,rt::Dsp56300Scaling::none)&&!rt::classifyDsp56300Accumulator56(0,static_cast<rt::Dsp56300Scaling>(3)),"classification malformed inputs");
 for(unsigned bad:{0xc00u,0x4000u,0x20000u,0x100000u,0x1000000u})check(!rt::testDsp56300Accumulator56({0,bad}),"unsupported actual modes/status");check(!rt::addDsp56300Accumulator56({mask+1,0},0)&&!rt::addDsp56300Accumulator56({0,0},mask+1),"invalid raw width");check(!rt::shiftLeftDsp56300Accumulator56({0,0},56)&&!rt::shiftRightDsp56300Accumulator56({0,0},56),"bounded shifts");check(!rt::multiplyDsp56300Fractional24({0,0},8388608,0,false),"invalid signed24");check(!rt::multiplyDsp56300Fractional24({0x7fffffffffffff,0},1,1,true),"wide MAC rejected rather than guessed flags");
 std::puts("PASS accumulator56 arithmetic/status, sticky flags, scaling, bounded MAC and malformed inputs");
}
