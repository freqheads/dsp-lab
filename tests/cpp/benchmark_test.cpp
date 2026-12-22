#include <dsp_lab/benchmark.hpp>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>
#include <stdexcept>

static bool forbidAllocation=false;
void* operator new(std::size_t size) {
    if(forbidAllocation)throw std::bad_alloc{};
    if(void* memory=std::malloc(size?size:1))return memory;
    throw std::bad_alloc{};
}
void operator delete(void* memory) noexcept {std::free(memory);}
void operator delete(void* memory,std::size_t) noexcept {std::free(memory);}

int main() {
    std::size_t calls=0;
    forbidAllocation=true;
    const auto raw=dsp_lab::benchmark::measure_batch([&]{++calls;},3,7);
    forbidAllocation=false;
    if(calls!=10||raw.iterations!=7||raw.warmupIterations!=3)return 1;
    if(!(raw.wallSeconds>0)||raw.cpuSeconds<0||!std::isfinite(raw.cpuSeconds))return 2;
    if(!*dsp_lab::benchmark::process_cpu_clock_name())return 3;
    bool rejected=false;
    try{dsp_lab::benchmark::measure_batch([&]{++calls;},1,0);}
    catch(const std::invalid_argument&){rejected=true;}
    if(!rejected||calls!=10)return 4;
    bool propagated=false;
    try{dsp_lab::benchmark::measure_batch([]{throw std::logic_error("operation failed");},0,1);}
    catch(const std::logic_error&){propagated=true;}
    if(!propagated)return 5;
    calls=0;
    const auto existing=dsp_lab::benchmark::measure([&]{++calls;},2,3,2);
    if(calls!=8||existing.iterations!=3||existing.repeats!=2)return 6;
    if(existing.minimumNanoseconds>existing.medianNanoseconds||
       existing.medianNanoseconds>existing.maximumNanoseconds)return 7;
    std::cout<<"benchmark contracts passed\n";
}
