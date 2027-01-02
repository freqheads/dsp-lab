// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_stack.hpp>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <type_traits>
static bool forbidAllocation=false;
void* operator new(std::size_t size){if(forbidAllocation)std::abort();if(auto*p=std::malloc(size?size:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void*p)noexcept{std::free(p);}void operator delete[](void*p)noexcept{std::free(p);}
#if defined(__cpp_sized_deallocation)
void operator delete(void*p,std::size_t)noexcept{std::free(p);}void operator delete[](void*p,std::size_t)noexcept{std::free(p);}
#endif
namespace rt=dsp_lab::runtime;using State=rt::Dsp56300Stack16;
static bool same(const State&a,const State&b){return a.slots==b.slots&&a.pointer==b.pointer&&a.count==b.count&&a.status==b.status;}
int main(){
 static_assert(std::is_trivially_copyable_v<State>);static_assert(noexcept(rt::popDsp56300Ssh24(std::declval<const State&>())));static_assert(noexcept(rt::pushDsp56300PcSr24(std::declval<const State&>(),0)));
 std::uint32_t random=0x7a5310b;const auto word=[&](){random^=random<<13;random^=random>>17;random^=random<<5;return random&0xffffffu;};unsigned cases=0;
 forbidAllocation=true;
 for(unsigned pointer=0;pointer<32;++pointer)for(unsigned count=0;count<32;++count)for(unsigned test=0;test<16;++test){
  State input{};input.pointer=pointer;input.count=count;input.status=word();for(auto&slot:input.slots)slot=(std::uint64_t(word())<<24u)|word();const auto original=input;const auto index=pointer&15u,value=word();
  assert(rt::validDsp56300Stack16(input));assert(rt::peekDsp56300Ssh24(input)==input.slots[index]>>24u);assert(rt::peekDsp56300Ssl24(input)==(input.slots[index]&0xffffffu));
  const auto raw=rt::popDsp56300Ssh24(input),pc=rt::popDsp56300Pc24(input),pair=rt::popDsp56300PcSr24(input);assert(bool(raw)==bool(index&&count)&&bool(pc)==bool(raw)&&bool(pair)==bool(raw));
  if(raw){assert(raw->value==input.slots[index]>>24u&&raw->state.pointer==pointer-1&&raw->state.count==count-1&&raw->state.slots==input.slots&&raw->state.status==input.status);assert(same(pc->state,raw->state)&&pc->value==raw->value);assert(pair->value==raw->value&&pair->state.slots==input.slots&&pair->state.pointer==pointer-1&&pair->state.count==count-1&&pair->state.status==(input.slots[index]&0xffffffu));}
  auto pushed=rt::pushDsp56300Ssh24(input,value);const auto call=rt::pushDsp56300PcSr24(input,value);assert(bool(pushed)==bool(index<15&&count<31)&&bool(call)==bool(pushed));
  if(pushed){const auto next=(pointer+1)&15u;assert(pushed->pointer==pointer+1&&pushed->count==count+1&&pushed->status==input.status&&pushed->slots[next]==((std::uint64_t(value)<<24u)|(input.slots[next]&0xffffffu)));assert(call->slots[next]==((std::uint64_t(value)<<24u)|input.status));for(unsigned i=0;i<16;++i)if(i!=next)assert(pushed->slots[i]==input.slots[i]&&call->slots[i]==input.slots[i]);const auto back=rt::popDsp56300Ssh24(*pushed),returned=rt::popDsp56300PcSr24(*call);assert(back&&back->value==value&&back->state.pointer==pointer&&back->state.count==count&&back->state.status==input.status);assert(returned&&returned->value==value&&returned->state.pointer==pointer&&returned->state.count==count&&returned->state.status==input.status);pushed->slots[0]^=1;assert(same(input,original));}
  const auto written=rt::writeDsp56300Ssl24(input,value);assert(written&&written->pointer==pointer&&written->count==count&&written->status==input.status&&written->slots[index]==((input.slots[index]&0xffffff000000ULL)|value));for(unsigned i=0;i<16;++i)if(i!=index)assert(written->slots[i]==input.slots[i]);assert(same(input,original));
  assert(!rt::pushDsp56300Ssh24(input,0x1000000)&&!rt::writeDsp56300Ssl24(input,0x1000000)&&!rt::pushDsp56300PcSr24(input,0x1000000));++cases;
 }
 State valid{};valid.pointer=4;valid.count=3;valid.status=0x123456;
 assert(rt::peekDsp56300Ssh24(valid).has_value()&&*rt::peekDsp56300Ssh24(valid)==0&&rt::peekDsp56300Ssl24(valid).has_value()&&*rt::peekDsp56300Ssl24(valid)==0);
 const auto zero=rt::popDsp56300Ssh24(valid),zeroPair=rt::popDsp56300PcSr24(valid);assert(zero&&zero->value==0&&zero->state.status==0x123456&&zeroPair&&zeroPair->value==0&&zeroPair->state.status==0);++cases;
 for(const auto edge:std::array<std::uint32_t,5>{{0u,1u,0x7fffffu,0x800000u,0xffffffu}}){const auto pushed=rt::pushDsp56300Ssh24(valid,edge),call=rt::pushDsp56300PcSr24(valid,edge);assert(pushed&&call&&rt::peekDsp56300Ssh24(*pushed)==edge&&rt::peekDsp56300Ssl24(*pushed)==0&&rt::peekDsp56300Ssl24(*call)==valid.status);++cases;}
 for(unsigned bad=0;bad<19;++bad){auto invalid=valid;if(bad==0)invalid.pointer=32;else if(bad==1)invalid.count=32;else if(bad==2)invalid.status=0x1000000;else invalid.slots[bad-3]=0x1000000000000ULL;const auto original=invalid;assert(!rt::validDsp56300Stack16(invalid)&&!rt::peekDsp56300Ssh24(invalid)&&!rt::peekDsp56300Ssl24(invalid)&&!rt::popDsp56300Ssh24(invalid)&&!rt::popDsp56300Pc24(invalid)&&!rt::popDsp56300PcSr24(invalid)&&!rt::pushDsp56300Ssh24(invalid,0)&&!rt::pushDsp56300PcSr24(invalid,0)&&!rt::writeDsp56300Ssl24(invalid,0)&&same(invalid,original));++cases;}
 forbidAllocation=false;std::cout<<"PASS explicit stack16 contracts cases="<<cases<<" widths/independentSP-SC/rawSSL/currentSR/copy/noallocation/noexcept/atomicreject=1\n";
}
