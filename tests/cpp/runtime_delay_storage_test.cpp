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


template<dsp_lab::runtime::DelayReset Reset>
void windowPolicies(){
    using D=dsp_lab::runtime::DelayLine<double,float,Reset>;
    D delay(0),other(0);delay.prepare(8);other.prepare(8);
    for(unsigned i=0;i<8;++i)other.write(101.+i);
    for(unsigned round=0;round<3;++round){
        delay.write(std::numeric_limits<double>::quiet_NaN());delay.reset();
        track=true;
        for(unsigned written=0;written<17;++written){
            typename D::IntegralWindow window;
            check(delay.integralWindow(1,6,window),"mixed policy integral window");
            for(unsigned age=1;age<=6;++age){double value=99;check(window.readNext(value)&&same(value,delay.read(double(age))),"mixed window/read bit agreement");}
            double untouched=77;check(!window.readNext(untouched)&&untouched==77,"exhausted mixed window");
            for(double age:{1.,2.5,5.75})check(same(delay.template readWithArithmetic<double>(age),delay.read(age)),"logical explicit arithmetic masks stale storage");
            typename D::RawIntegralWindow raw;
            if constexpr(Reset==dsp_lab::runtime::DelayReset::logical){
                if(written<8){
                    check(other.rawIntegralWindow(1,4,raw),"materialized owner raw window");
                    check(!delay.rawIntegralWindow(1,4,raw),"logical raw access rejects hidden storage");
                    typename D::ReverseSpan span;check(raw.readNextSpan(span)&&span.size==4&&span.data[3]==108.,"failed raw request preserves borrowed cursor");
                }else check(delay.rawIntegralWindow(1,6,raw),"logical full raw history");
            }else check(delay.rawIntegralWindow(1,6,raw),"physical mixed raw history");
            delay.write(double(written+1)/7.);
        }
        track=false;
    }
}

int main(){
    windowPolicies<dsp_lab::runtime::DelayReset::physical>();
    windowPolicies<dsp_lab::runtime::DelayReset::logical>();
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
