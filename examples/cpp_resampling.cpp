// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

int main() {
    namespace rt = dsp_lab::runtime;
    constexpr double pi = 3.141592653589793238462643383279502884;
    constexpr std::size_t tableSize = 2048;
    const auto signal = [=](double position) {
        return .2 * std::sin(2. * pi * 7. * position / tableSize) +
               .1 * std::cos(2. * pi * 181. * position / tableSize);
    };
    std::array<double, tableSize> table{};
    for (std::size_t i = 0; i < table.size(); ++i)
        table[i] = signal(static_cast<double>(i));

    rt::WindowedSincReader<> reader;
    if (!reader.prepare(1., rt::SincPhaseInterpolation::linear)) return 1;
    double maximumError = 0.;
    for (int i = -500; i < 500; ++i) {
        const double position = i * .713 + .123;
        double value = 0.;
        if (!reader.readPeriodic(table.data(), table.size(), position, value)) return 2;
        maximumError = std::max(maximumError, std::abs(value - signal(position)));
    }

    constexpr std::size_t capacity = 256;
    rt::DelayLine<double> history(0.);
    history.prepare(capacity);
    for (std::size_t i = 0; i < capacity; ++i) history.write(.25);
    double dc = 0.;
    if (!reader.readHistory(history, capacity, 40.375, dc)) return 3;
    if (std::abs(dc - .25) > 1e-14) return 4;
    std::printf("Windowed sinc periodic multisine maximum error %.6g; history DC %.6f\n",
                maximumError, dc);
}
