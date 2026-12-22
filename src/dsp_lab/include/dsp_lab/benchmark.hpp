#pragma once
// Non-realtime benchmark helper, deliberately separate from runtime.hpp.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>
namespace dsp_lab { namespace benchmark {
struct Timing {
    double minimumNanoseconds=0,medianNanoseconds=0,maximumNanoseconds=0;
    std::size_t iterations=0,repeats=0;
};
// Operation mutates externally owned state/output buffers. Compiler fences
// prevent removal of intermediate buffer writes. Inspect/consume outputs in
// the caller too. Times include call/fence overhead; compare like workloads.
template<class Operation> Timing measure(Operation operation,std::size_t warmup=32,
        std::size_t iterations=1000,std::size_t repeats=7) {
    if(iterations==0 || repeats==0 || repeats>1000)throw std::invalid_argument("Invalid benchmark dimensions");
    for(std::size_t i=0;i<warmup;++i){operation();std::atomic_signal_fence(std::memory_order_seq_cst);}
    std::vector<double> times;times.reserve(repeats);
    for(std::size_t r=0;r<repeats;++r) {
        const auto start=std::chrono::steady_clock::now();
        for(std::size_t i=0;i<iterations;++i){operation();std::atomic_signal_fence(std::memory_order_seq_cst);}
        const auto stop=std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double,std::nano>(stop-start).count()/double(iterations));
    }
    std::sort(times.begin(),times.end());
    const auto middle=times.size()/2;
    const double median=times.size()%2?times[middle]:.5*(times[middle-1]+times[middle]);
    return {times.front(),median,times.back(),iterations,repeats};
}
}} // namespace dsp_lab::benchmark
