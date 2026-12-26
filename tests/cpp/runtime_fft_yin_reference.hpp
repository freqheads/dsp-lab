// SPDX-License-Identifier: MIT
#pragma once
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace independent_fixture {
// Independent chronological input indexing and positive-term accumulation.
// No proposal header/accumulator/FFT, tracker policy or current rolling state.
// Long double is a diagnostic reference, not a universal exact-real oracle.
inline std::vector<long double> directWindow(const std::vector<double>& chronological,
        std::size_t window, std::size_t lastLag, bool roundPairSquaresToDouble) {
    if (window < 2 || chronological.size() < window + lastLag)
        throw std::invalid_argument("Incomplete direct-window fixture");
    std::vector<long double> result(lastLag + 1, 0.L);
    const auto end = chronological.size() - 1;
    for (std::size_t lag = 1; lag <= lastLag; ++lag) {
        for (std::size_t j = 0; j < window; ++j) {
            if (roundPairSquaresToDouble) {
                const double delta = chronological[end - j] - chronological[end - j - lag];
                volatile double term = delta * delta;
                result[lag] += static_cast<long double>(term);
            } else {
                const long double delta = static_cast<long double>(chronological[end - j])
                                        - static_cast<long double>(chronological[end - j - lag]);
                result[lag] += delta * delta;
            }
        }
    }
    return result;
}
inline long double uncenteredWindowEnergy(const std::vector<double>& chronological,
                                         std::size_t window) {
    if (window == 0 || chronological.size() < window)
        throw std::invalid_argument("Incomplete uncentered-energy fixture");
    long double sum = 0.L;
    for (std::size_t j = chronological.size() - window; j < chronological.size(); ++j) {
        const auto value = static_cast<long double>(chronological[j]); sum += value * value;
    }
    return sum;
}
// Independent O(NW) circular-correlation identity fixture. positive=false is
// a deliberate wrong-orientation negative control, not a candidate backend.
inline long double circularCorrelation(const std::vector<double>& newestFirst,
        std::size_t window, std::size_t n, std::size_t lag, bool positive) {
    long double result = 0.L;
    for (std::size_t j = 0; j < window; ++j) {
        const auto index = positive ? (j + lag) % n : (j + n - lag) % n;
        const double b = index < newestFirst.size() ? newestFirst[index] : 0.;
        result += static_cast<long double>(newestFirst[j]) * static_cast<long double>(b);
    }
    return result;
}
} // namespace independent_fixture
