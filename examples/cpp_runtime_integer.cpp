// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_integer.hpp>
#include <cstdio>

int main() {
    const std::array<std::int32_t, 5> coefficients{1, 1, -2, 3, -4};
    // Each row is one term, with two independent input/history lanes.
    const std::array<std::array<std::int32_t, 2>, 5> values{{
        {{2097152, -2097152}}, {{2097152, -2097152}},
        {{0, 1}}, {{0, 2}}, {{0, 3}}
    }};
    const auto sums = dsp_lab::runtime::dot5I32x2(coefficients, values);
    std::printf("%lld %lld\n", static_cast<long long>(sums[0]),
                static_cast<long long>(sums[1]));
}
