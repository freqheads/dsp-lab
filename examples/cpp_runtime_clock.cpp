// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_clock.hpp>
#include <cstdio>

int main() {
    dsp_lab::runtime::IntegerRateFrameMapper mapper;
    if (!mapper.configure(44100, 48000)) return 1;
    std::uint64_t eventFrame = 0;
    dsp_lab::runtime::FrameLocation location;
    if (!mapper.ceil(147, eventFrame) || !mapper.locate(0, 120, location)) return 2;
    std::printf("event %llu\nlocation %lld %.12f\n",
                static_cast<unsigned long long>(eventFrame),
                static_cast<long long>(location.frame), location.fraction);
}
