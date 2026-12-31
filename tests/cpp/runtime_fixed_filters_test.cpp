// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <array>
#include <cstdlib>
#include <iostream>
#include <type_traits>

namespace rt = dsp_lab::runtime;
using Coefficients = rt::FixedFirstOrder24Q22Coefficients;
using State = rt::FixedFirstOrder24Q22State;
static_assert(noexcept(rt::fixedFirstOrder24Q22(0, Coefficients{}, std::declval<State&>())));
static_assert(noexcept(std::declval<State&>().reset()));
static_assert(std::is_trivially_copyable_v<State>);

// Independent integer oracle: truncating division and signed remainder,
// nearest selection by magnitude, never the implementation's bit/floor path.
std::int32_t oracle(std::int32_t x, const Coefficients& c, State& s) {
    const std::int64_t sum = std::int64_t(c.b0) * x
        + std::int64_t(c.b1) * s.previousInput
        + std::int64_t(c.feedback) * s.previousOutput;
    constexpr std::int64_t divisor = 4194304;
    auto q = sum / divisor;
    const auto r = std::abs(sum % divisor);
    if (r * 2 > divisor || (r * 2 == divisor && q % 2 != 0))
        q += sum < 0 ? -1 : 1;
    q = q < -8388608 ? -8388608 : (q > 8388607 ? 8388607 : q);
    s.previousInput = x;
    s.previousOutput = static_cast<std::int32_t>(q);
    return s.previousOutput;
}
void require(bool condition) { if (!condition) std::abort(); }
std::uint32_t rng = 0x4112026;
std::int32_t word() {
    rng = rng * 1664525u + 1013904223u;
    return static_cast<std::int32_t>(rng & 0xffffffu) - 8388608;
}
void check(std::int32_t x, const Coefficients& c, State& actual, State& expected) {
    const auto y = rt::fixedFirstOrder24Q22(x, c, actual);
    require(y == oracle(x, c, expected));
    require(actual.previousInput == x && actual.previousInput == expected.previousInput);
    require(actual.previousOutput == y && actual.previousOutput == expected.previousOutput);
}

int main(int argc, char**) {
    if (argc > 1) {
        Coefficients c; State s; std::int32_t x;
        while (std::cin >> c.b0 >> c.b1 >> c.feedback >> x >> s.previousInput >> s.previousOutput) {
            const auto y = rt::fixedFirstOrder24Q22(x, c, s);
            std::cout << y << ' ' << s.previousInput << ' ' << s.previousOutput << '\n';
        }
        return std::cin.eof() ? 0 : 1;
    }
    // Both signs, even/odd ties, zero, saturation and near-rail sums.
    constexpr std::array<std::int32_t, 11> edges{
        -8388608, -8388607, -4194304, -5, -3, -1, 0, 1, 3, 5, 8388607};
    for (auto b : edges) for (auto x : edges) for (auto history : edges) {
        const Coefficients c{b, -2097152, 8388607};
        State a{history, history}, e = a;
        check(x, c, a, e);
    }
    for (auto x : edges) {
        State a, e;
        check(x, {2097152, 0, 0}, a, e);
    }
    // Arbitrary signed24 coefficients, state and input exercise the full bound.
    for (unsigned i = 0; i < 50000; ++i) {
        const Coefficients c{word(), word(), word()};
        State a{word(), word()}, e = a;
        check(word(), c, a, e);
    }
    // Coefficient changes preserve history; rate is deliberately not an input.
    // Separate channels and different caller block partitions must be identical.
    std::array<std::int32_t, 1021> inputs{};
    for (auto& x : inputs) x = word();
    const std::array<Coefficients, 4> coefficients{{
        {2097152, 0, 2097152}, {4194304, -4194304, 4000000},
        {8388607, -8388608, 8388607}, {0, 0, 0}}};
    std::array<std::array<std::int32_t, 1021>, 2> outputs{};
    for (auto block : {1u, 7u, 64u, 256u, 1021u}) {
        std::array<State, 2> actual{}, expected{};
        for (unsigned start = 0; start < inputs.size(); start += block) {
            for (unsigned j = start; j < start + block && j < inputs.size(); ++j) {
                if (j == 333 || j == 777) {
                    for (auto& s : actual) { s.reset(); s.reset(); }
                    expected = {};
                }
                for (unsigned channel = 0; channel < 2; ++channel) {
                    // Unary negation safe here except the most negative word.
                    const auto x = channel ? inputs[j] / 2 : inputs[j];
                    check(x, coefficients[(j / 113) % 4], actual[channel], expected[channel]);
                    if (block == 1) outputs[channel][j] = actual[channel].previousOutput;
                    else require(outputs[channel][j] == actual[channel].previousOutput);
                }
            }
        }
        auto copy = actual[0];
        require(copy.previousInput == actual[0].previousInput);
        check(10, coefficients[0], copy, expected[0]);
        actual[0].reset();
        require(actual[0].previousInput == 0 && actual[0].previousOutput == 0);
    }
    std::cout << "fixed first-order contracts passed: extremes, ties, 50000 random, blocks, channels, reset\n";
}
