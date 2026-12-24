// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_delay.hpp>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace {
bool track = false;
std::size_t allocations = 0, checks = 0;
void require(bool value, const char* message) {
    if (!value) { std::fprintf(stderr, "%s\n", message); std::abort(); }
    ++checks;
}
template<class T> bool same(T a,T b) { return std::memcmp(&a,&b,sizeof(T))==0; }
struct Counted {
    double value = 0;
    static inline std::size_t assignments = 0;
    Counted() = default;
    Counted(double x):value(x){}
    Counted(const Counted&) = default;
    Counted& operator=(const Counted& x) { value=x.value; ++assignments; return *this; }
    explicit operator double() const { return value; }
};
template<class T,class Storage> void sequence() {
    using namespace dsp_lab::runtime;
    for (const auto capacity : {4u,17u,257u,4099u}) {
        DelayLine<T,Storage> physical(T(0));
        DelayLine<T,Storage,DelayReset::logical> logical(T(0));
        require(same(physical.read(T(1)),logical.read(T(1))),"unprepared reset policies");
        logical.reset();logical.write(T(1));
        physical.prepare(capacity);logical.prepare(capacity);
        track=true;
        for (unsigned at=0;at<capacity*4+41;++at) {
            if (at==0 || at==1 || at==3 || at==capacity-1 || at==capacity+3 || at==capacity*3) {
                physical.reset();logical.reset();
            }
            const T ages[]{T(-1),T(0),T(1),T(1.00003),T(1.5),T(2.999),
                T(capacity)-T(2),T(capacity)*T(.497)+T(.001),
                std::numeric_limits<T>::quiet_NaN(),std::numeric_limits<T>::infinity(),
                -std::numeric_limits<T>::infinity()};
            for (const T age : ages)
                require(same(physical.read(age),logical.read(age)),"logical/physical fractional read bits");
            T input=T(int(at%37)-18)*T(.03125);
            if(at%19==0)input=-T(0);
            if(at%23==0)input=T(1e-21);
            if(at%127==0)input=std::numeric_limits<T>::quiet_NaN();
            if(at%131==0)input=std::numeric_limits<T>::infinity();
            physical.write(input);logical.write(input);
        }
        track=false;
        // Reprepare changes capacity, clears the previous generation and keeps
        // read-before-write latency identical at every fractional boundary.
        physical.prepare(29);logical.prepare(29);
        for(T age : {T(1),T(1.5),T(27)})
            require(same(physical.read(age),logical.read(age)),"reprepare clears logical generation");
    }
}
}
void* operator new(std::size_t n) { if(track)++allocations; if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc(); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
void operator delete[](void* p,std::size_t) noexcept { std::free(p); }
int main() {
    using namespace dsp_lab::runtime;
    sequence<double,double>();sequence<double,float>();sequence<float,float>();
    DelayLine<double,Counted,DelayReset::logical> logical;
    DelayLine<double,Counted> physical;
    logical.prepare(65539);physical.prepare(65539);
    logical.write(1);physical.write(1);Counted::assignments=0;
    track=true;
    for(unsigned n=0;n<1000;++n)logical.reset();
    require(Counted::assignments==0,"logical reset touches no stored sample at any capacity");
    physical.reset();
    require(Counted::assignments==65539,"physical default retains full zero fill");
    require(same(logical.read(1.),0.),"stale written value masked after logical reset");
    track=false;
    require(allocations==0,"processing and either reset policy allocate nothing");
    std::printf("delay reset contracts pass: %zu bit/latency/boundary checks; constant reset; no allocations\n",checks);
}
