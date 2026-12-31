// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_fixed_fifo.hpp>
#include <array>
#include <cstdint>
#include <iostream>

int main() {
    using Frame = std::array<std::int32_t, 2>;
    dsp_lab::runtime::FixedFifo<Frame, 8192> queue;
    const std::array<Frame, 512> actualColdPrefill{};
    if (!queue.prepare(actualColdPrefill.data(), actualColdPrefill.size())) return 1;
    Frame oldest{1, 1};
    if (!queue.pop(oldest) || oldest != Frame{0, 0}) return 2;
    auto candidate = queue;
    if (!candidate.push(Frame{-8388608, 8388607})) return 3;
    std::cout << "original " << queue.size() << " candidate " << candidate.size() << '\n';
}
