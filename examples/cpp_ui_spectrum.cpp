// SPDX-License-Identifier: MIT
#include <array>
#include <cstdio>
#include <dsp_lab/ui_spectrum.hpp>

int main() {
    const std::array<double, 5> power{{0., 0., 1., 0., 0.}};
    const std::array<double, 5> kernel{{1., 4., 6., 4., 1.}};
    std::array<double, 5> display{};
    if (!dsp_lab::ui::smoothSpectrumNeighbors(power.data(), power.size(), kernel.data(),
            2, display.data(), dsp_lab::ui::SpectrumBoundary::Clamp))
        return 1;
    for (std::size_t i = 0; i < display.size(); ++i)
        std::printf("%s%g", i ? " " : "", display[i]);
    std::puts("");
}
