#include "allocation_test_attributes.hpp"
// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_certified_history.hpp>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>

using namespace dsp_lab::runtime;
static bool failAllocation=false;
static std::size_t allocations=0,checks=0;
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t n){++allocations;if(failAllocation)throw std::bad_alloc();if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p)noexcept{::operator delete(p);}
static void check(bool b){++checks;if(!b)std::abort();}
static std::uint32_t bits(float f){std::uint32_t b;std::memcpy(&b,&f,4);return b;}
int main(){
 using H=CertifiedDelayHistory<float>;
 static_assert(!std::is_copy_constructible_v<H>&&!std::is_move_constructible_v<H>);
 H h;check(!h.prepared()&&!h.write(.5f)&&!h.reset());check(h.prepare(3,8.f));check(h.capacity()==4);
 for(float x:{1.f,-0.f,2.f,3.f})check(h.write(x));
 const auto epoch=h.epoch();const auto cap=h.capacity();const auto sample=h.underlying().read(1.f);
 for(float bad:{0.f,-1.f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::denorm_min()})check(!h.prepare(32,bad));
 check(h.epoch()==epoch&&h.capacity()==cap&&bits(h.underlying().read(1.f))==bits(sample));
 failAllocation=true;bool failed=false;try{h.prepare(129,8.f);}catch(const std::bad_alloc&){failed=true;}failAllocation=false;
 check(failed&&h.epoch()==epoch&&h.capacity()==cap&&bits(h.underlying().read(1.f))==bits(sample));
 H::ReadBorrow a,b;check(h.borrow(a)&&h.borrow(b)&&h.activeBorrows()==2);
 H::ReadBorrow::RawWindow window;check(a.rawIntegralWindow(1,2,window));
 check(!h.prepare(129,8.f)&&!h.reset()&&!h.write(.25f));check(h.epoch()==epoch);
 a.release();check(h.activeBorrows()==1);DelayLine<float>::ReverseSpan span{nullptr,87};
 check(!window.readNextSpan(span)&&span.size==87);b.release();check(h.activeBorrows()==0);
 check(h.borrow(a));check(!window.readNextSpan(span)&&span.size==87);a.release();
 check(h.reset());check(h.certified());
 const std::array<float,8> values{0.f,-0.f,.25f,-8.f,8.f,std::numeric_limits<float>::denorm_min(),std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()};
 for(float value:values){check(h.write(value));check(h.borrow(a));check(a.rawIntegralWindow(1,1,window));check(window.readNextSpan(span));check(bits(span.data[span.size-1])==bits(value));a.release();}
 check(!h.certified());for(int i=0;i<4;++i)check(h.write(.25f));check(h.certified()&&h.unsafeSlotCount()==0);
 auto before=allocations;for(unsigned i=0;i<4096;++i){check(h.write(i%3?.25f:-0.f));if(i%128==0)check(h.reset());}check(before==allocations);
 CertifiedDelayHistory<float,std::uint8_t> narrow;check(narrow.prepare(4,8.f));for(unsigned i=1;i<255;++i)check(narrow.write(.25f));
 check(!narrow.write(.5f)&&!narrow.reset()&&!narrow.prepare(8,8.f));
 CertifiedDelayHistory<float,std::uint8_t>::ReadBorrow token;
 for(unsigned i=0;i<255;++i){check(narrow.borrow(token));token.release();}check(!narrow.borrow(token));
 std::printf("{\"pass\":true,\"checks\":%zu,\"allocation_failure_transaction\":true}\n",checks);
}

DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* p, std::size_t) noexcept { ::operator delete[](p); }
