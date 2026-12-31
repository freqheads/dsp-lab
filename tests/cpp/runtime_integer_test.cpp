// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using Coefficients = std::array<std::int32_t, 5>;
using Values = std::array<std::array<std::int32_t, 2>, 5>;
using Sums = std::array<std::int64_t, 2>;
using dsp_lab::runtime::dot5I32x2;
using dsp_lab::runtime::IntegerDotBackend;
std::uint64_t cases = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s (case %llu)\n", message,
                     static_cast<unsigned long long>(cases));
        std::exit(1);
    }
}

// Independent signed-magnitude oracle: unsigned products and sign-aware
// magnitude addition/subtraction, rather than signed64 multiply/accumulate.
std::uint64_t magnitude(std::int32_t x) {
    return x < 0 ? std::uint64_t(-std::int64_t(x)) : std::uint64_t(x);
}
std::int64_t oracle(const Coefficients& c, const Values& x, std::size_t lane) {
    bool negative = false;
    std::uint64_t sum = 0;
    for (std::size_t term = 0; term < c.size(); ++term) {
        const auto product = magnitude(c[term]) * magnitude(x[term][lane]);
        const bool productNegative = (c[term] < 0) != (x[term][lane] < 0);
        if (negative == productNegative) {
            sum += product;
        } else if (sum >= product) {
            sum -= product;
        } else {
            sum = product - sum;
            negative = productNegative;
        }
        check(sum <= std::uint64_t(std::numeric_limits<std::int64_t>::max()) +
                         std::uint64_t(negative), "fixture has valid ordered partial sum");
    }
    if (!negative) return static_cast<std::int64_t>(sum);
    if (sum == (std::uint64_t(1) << 63)) return std::numeric_limits<std::int64_t>::min();
    return -static_cast<std::int64_t>(sum);
}

void test(const Coefficients& c, const Values& x) {
    ++cases;
    const Coefficients savedC = c;
    const Values savedX = x;
    const Sums expected{oracle(c, x, 0), oracle(c, x, 1)};
#ifdef DSP_LAB_DIAGNOSTIC_INTEGER_TEST
    // Separate diagnostic builds do not alter the original optimized test.
    const auto portable = dot5I32x2<IntegerDotBackend::portable>(c, x);
    const auto native = dot5I32x2<IntegerDotBackend::native>(c, x);
    const auto selected = dot5I32x2(c, x);
    if (cases == 1 || portable != expected || native != expected || selected != expected) {
        std::fprintf(stderr, "integer mismatch case %llu\ncoefficients:",
                     static_cast<unsigned long long>(cases));
        for (const auto coefficient : c)
            std::fprintf(stderr, " %lld", static_cast<long long>(coefficient));
        std::fprintf(stderr, "\nvalues:");
        for (const auto& pair : x)
            std::fprintf(stderr, " [%lld,%lld]", static_cast<long long>(pair[0]),
                         static_cast<long long>(pair[1]));
        std::fprintf(stderr, "\nexpected [%lld,%lld] portable [%lld,%lld]"
                     " native [%lld,%lld] default [%lld,%lld]\n",
                     static_cast<long long>(expected[0]), static_cast<long long>(expected[1]),
                     static_cast<long long>(portable[0]), static_cast<long long>(portable[1]),
                     static_cast<long long>(native[0]), static_cast<long long>(native[1]),
                     static_cast<long long>(selected[0]), static_cast<long long>(selected[1]));
        constexpr auto firstCaseProduct = std::int64_t{1} << 62;
        std::fprintf(stderr, "magnitude(INT32_MIN)=%llu literal2^62=%lld"
                     " expected-is-literal=%d,%d portable-is-literal=%d,%d\n",
                     static_cast<unsigned long long>(magnitude(std::numeric_limits<std::int32_t>::min())),
                     static_cast<long long>(firstCaseProduct),
                     int(expected[0] == firstCaseProduct), int(expected[1] == firstCaseProduct),
                     int(portable[0] == firstCaseProduct), int(portable[1] == firstCaseProduct));
    }
#endif
    check(dot5I32x2<IntegerDotBackend::portable>(c, x) == expected, "portable exact oracle");
    check(dot5I32x2<IntegerDotBackend::native>(c, x) == expected, "native exact oracle");
    check(dot5I32x2(c, x) == expected, "default exact oracle");
    check(c == savedC && x == savedX, "caller inputs unchanged");
}

std::uint32_t randomWord(std::uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void endpoints() {
    constexpr auto low = std::numeric_limits<std::int32_t>::min();
    constexpr auto high = std::numeric_limits<std::int32_t>::max();
    // Independent full-width products must never become a horizontal sum.
    // Keep a literal expectation alongside the signed-magnitude oracle.
    const Coefficients fullWidth{low, 0, 0, 0, 0};
    const Values fullWidthValues{{{{low, low}}, {{0, 0}}, {{0, 0}}, {{0, 0}}, {{0, 0}}}};
    constexpr auto product = std::int64_t{1} << 62;
    check(dot5I32x2<IntegerDotBackend::portable>(fullWidth, fullWidthValues) ==
              Sums{product, product}, "independent literal full-width products");
    const std::array<std::int32_t, 9> boundaries{low, low + 1, -8388608, -1, 0, 1,
                                               8388607, high - 1, high};
    // Full signed32 multiplication endpoints, each possible term placement,
    // unequal lanes and lane swapping. Only one product is live, so no overflow.
    for (const auto coefficient : boundaries) {
        for (const auto first : boundaries) {
            for (const auto second : boundaries) {
                for (std::size_t term = 0; term < 5; ++term) {
                    Coefficients c{};
                    Values x{};
                    c[term] = coefficient;
                    x[term] = {first, second};
                    test(c, x);
                }
            }
        }
    }
    // Exact INT64 endpoints and cancellation, with every partial sum in range.
    test({low, low, low, 0, 0}, {{{{high, high}}, {{high, high}}, {{2, 1}}, {{0, 0}}, {{0, 0}}}});
    test({low, low, 1, 0, 0}, {{{{low, high}}, {{-high, -high}}, {{high, -high}}, {{0, 0}}, {{0, 0}}}});
    test({high, high, high, high, 0}, {{{{high, high}}, {{high, -high}}, {{1, -high}}, {{1, high}}, {{0, 0}}}});
    // Negative control for per-product rounding: two half-quantum products must
    // remain a complete integer sum; the primitive must never round each term.
    const Coefficients c{1, 1, 0, 0, 0};
    const Values x{{{{2097152, -2097152}}, {{2097152, 2097152}}, {{0, 0}}, {{0, 0}}, {{0, 0}}}};
    test(c, x);
    check(dot5I32x2(c, x) == Sums{4194304, 0}, "no per-product rounding or cross-lane reduction");
}

void signed24() {
    const std::array<std::int32_t, 7> words{-8388608, -8388607, -1, 0, 1, 8388606, 8388607};
    // All endpoint combinations repeated across five terms, plus alternating
    // cancellation patterns. The two lanes never share a reduction.
    for (const auto c0 : words) for (const auto x0 : words) for (const auto x1 : words) {
        Coefficients c{c0, c0, c0, c0, c0};
        Values x{};
        x.fill({x0, x1});
        test(c, x);
        c[1] = -c0 / 2;
        c[3] = -c0 / 2;
        test(c, x);
    }
    std::uint32_t state = 0x623af2b1u;
    for (unsigned iteration = 0; iteration < 100000; ++iteration) {
        Coefficients c{};
        Values x{};
        for (std::size_t term = 0; term < c.size(); ++term) {
            c[term] = static_cast<std::int32_t>(randomWord(state) & 0xffffffu) - 8388608;
            for (auto& lane : x[term])
                lane = static_cast<std::int32_t>(randomWord(state) & 0xffffffu) - 8388608;
        }
        test(c, x);
        Values swapped = x;
        for (auto& pair : swapped) std::swap(pair[0], pair[1]);
        const auto ordinary = dot5I32x2(c, x);
        const auto reversed = dot5I32x2(c, swapped);
        check(ordinary[0] == reversed[1] && ordinary[1] == reversed[0], "independent lane swap");
    }
}
} // namespace

int main() {
    static_assert(noexcept(dot5I32x2(Coefficients{}, Values{})), "no exceptions");
    endpoints();
    signed24();
    std::printf("integer runtime contracts passed: %llu cases\n", static_cast<unsigned long long>(cases));
}
