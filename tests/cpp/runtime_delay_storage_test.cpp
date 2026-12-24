// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_delay.hpp>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <type_traits>

namespace {
bool track=false;std::size_t allocations=0,checks=0;
void check(bool value,const char* message){if(!value){std::fprintf(stderr,"%s\n",message);std::abort();}++checks;}
bool same(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
}
void* operator new(std::size_t size){if(track)++allocations;if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t size){return ::operator new(size);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}

int main(){
    using dsp_lab::runtime::DelayLine;
    static_assert(std::is_same<decltype(DelayLine<double,float>{}.read(.5)),double>::value,"wide read API");
    DelayLine<double,float> mixed;
    check(same(mixed.read(1),0),"unprepared read");mixed.write(1);mixed.reset();
    for(std::size_t capacity:{std::size_t(4),std::size_t(17),std::size_t(257),std::size_t(262147)}){
        DelayLine<double> expected(0);mixed.prepare(capacity);expected.prepare(capacity);
        std::uint32_t state=73;
        track=true;
        for(std::size_t i=0;i<capacity+8192;++i){
            state=state*1664525u+1013904223u;
            const double input=i%23==0?1e-21:i%29==0?-0.:(double(state)-2147483648.)/1073741824.;
            const double quantized=double(float(std::abs(input)<1e-20?0.:input));
            const double delays[]{1.,1.00003,3.5,double(capacity)-2.001,double(capacity)*.49+.001,
                -1.,std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()};
            for(double delay:delays)check(same(mixed.read(delay),expected.read(delay)),"storage/wide arithmetic oracle");
            mixed.write(input);expected.write(quantized);
            if(i==capacity+4095){mixed.reset();expected.reset();}
        }
        track=false;
    }
    // At a large ring coordinate, float arithmetic discards a small fractional
    // offset even when every stored sample is exactly representable in float.
    DelayLine<double> wide;DelayLine<float> narrow;DelayLine<double,float> separated;
    constexpr std::size_t capacity=262147;
    wide.prepare(capacity);narrow.prepare(capacity);separated.prepare(capacity);
    track=true;
    for(std::size_t i=0;i<capacity;++i){const double v=double(int(i%17)-8)*.125;wide.write(v);narrow.write(float(v));separated.write(v);}
    const double age=131072.001;
    check(same(wide.read(age),separated.read(age)),"wide coordinate/interpolation retained");
    check(std::abs(wide.read(age)-double(narrow.read(float(age))))>1e-5,"narrow coordinate counterexample retained");
    track=false;check(allocations==0,"no read/write/reset allocation");
    std::printf("delay storage contracts pass: %zu checks; narrow-coordinate counterexample; no runtime allocations\n",checks);
}
