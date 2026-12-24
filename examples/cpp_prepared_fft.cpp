// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_prepared_fft.hpp>
#include <array>
#include <cmath>
#include <cstdio>

int main() {
    using Plan = dsp_lab::runtime::PreparedRadix2FFT<4096, float>;
    Plan plan;
    // Perform this setup once while audio is stopped. Logical sizes can then
    // change per transform without table preparation or allocation.
    if (!plan.prepare(4096)) return 1;
    std::array<Plan::Complex, 4096> values{};
    for (std::size_t size : {64U, 128U, 256U, 512U, 1024U, 2048U, 4096U}) {
        values.fill({17.f, -9.f});
        for (std::size_t i = 0; i < size; ++i) values[i] = {};
        values[0] = {1.f, 0.f};
        if (!plan.forward(values, size) || !plan.inverse(values, size)) return 2;
        if (std::abs(values[0].real() - 1.f) > 1e-5f) return 3;
        for (std::size_t i = size; i < values.size(); ++i)
            if (values[i] != Plan::Complex(17.f, -9.f)) return 4;
        std::printf("N=%zu impulse round trip; suffix preserved\n", size);
    }
    plan.reset(); // Further transforms fail until another successful prepare.
    return plan.forward(values) ? 5 : 0;
}
