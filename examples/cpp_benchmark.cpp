// Synthetic timing/API demonstration; not an audio-quality or speedup claim.
#include <dsp_lab/benchmark.hpp>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>

int main() {
    std::array<float,128> input{},state{};
    for(std::size_t i=0;i<input.size();++i)input[i]=float(i)/128.f;
    const auto result=dsp_lab::benchmark::measure_batch([&]{
        for(std::size_t i=0;i<state.size();++i)state[i]+=.01f*(input[i]-state[i]);
    },32,1000);
    double checksum=0;
    for(float value:state){if(!std::isfinite(value))return 1;checksum+=value;}
    std::cout<<std::setprecision(17)
        <<"{\"wall_seconds\":"<<result.wallSeconds
        <<",\"cpu_seconds\":"<<result.cpuSeconds
        <<",\"iterations\":"<<result.iterations
        <<",\"warmup_iterations\":"<<result.warmupIterations
        <<",\"checksum\":"<<checksum
        <<",\"cpu_clock\":\""<<dsp_lab::benchmark::process_cpu_clock_name()<<"\"}\n";
}
