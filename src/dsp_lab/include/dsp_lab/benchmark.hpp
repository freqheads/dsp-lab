#pragma once
// Non-realtime benchmark helper, deliberately separate from runtime.hpp.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <ctime>
#include <stdexcept>
#include <vector>
namespace dsp_lab { namespace benchmark {
struct Timing {
    double minimumNanoseconds=0,medianNanoseconds=0,maximumNanoseconds=0;
    std::size_t iterations=0,repeats=0;
};
// Raw elapsed totals for one batch, not per-operation averages. Warmup and
// output validation/checksums are outside the measured interval. This helper
// owns no buffers; operation owns its state and must not allocate if allocation
// freedom is part of the caller's benchmark objective.
struct BatchTiming {
    double wallSeconds=0,cpuSeconds=0;
    std::size_t iterations=0,warmupIterations=0;
};
inline const char* process_cpu_clock_name() noexcept {
#if defined(CLOCK_PROCESS_CPUTIME_ID)
    return "clock_gettime(CLOCK_PROCESS_CPUTIME_ID)";
#else
    return "std::clock";
#endif
}
inline double process_cpu_seconds() {
#if defined(CLOCK_PROCESS_CPUTIME_ID)
    ::timespec now{};
    if(::clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&now)!=0)
        throw std::runtime_error("Process CPU clock unavailable");
    return double(now.tv_sec)+double(now.tv_nsec)*1.e-9;
#else
    const auto now=std::clock();
    if(now==std::clock_t(-1))throw std::runtime_error("Process CPU clock unavailable");
    return double(now)/double(CLOCKS_PER_SEC);
#endif
}
// No allocation, sorting, reset or I/O occurs in the measured loop. Compiler
// fences and timer overhead remain included; do not subtract a fitted cost.
// Operation exceptions propagate. Validate/consume its output after this call.
template<class Operation> BatchTiming measure_batch(Operation operation,
        std::size_t warmup=32,std::size_t iterations=1000) {
    if(iterations==0)throw std::invalid_argument("Iterations must be positive");
    for(std::size_t i=0;i<warmup;++i){operation();std::atomic_signal_fence(std::memory_order_seq_cst);}
    const auto cpuStart=process_cpu_seconds();
    const auto wallStart=std::chrono::steady_clock::now();
    for(std::size_t i=0;i<iterations;++i){operation();std::atomic_signal_fence(std::memory_order_seq_cst);}
    const auto wallStop=std::chrono::steady_clock::now();
    const auto cpuStop=process_cpu_seconds();
    const auto wall=std::chrono::duration<double>(wallStop-wallStart).count();
    const auto cpu=cpuStop-cpuStart;
    if(!std::isfinite(wall)||!std::isfinite(cpu)||wall<=0||cpu<0)
        throw std::runtime_error("Invalid elapsed benchmark time");
    return {wall,cpu,iterations,warmup};
}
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
