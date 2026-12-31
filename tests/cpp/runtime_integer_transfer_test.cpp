// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_integer.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {
using Input = std::array<std::int64_t, 2>;
using Output = std::array<std::int32_t, 2>;
using dsp_lab::runtime::IntegerTransferBackend;
using dsp_lab::runtime::roundShiftEvenClampI64x2;
constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
std::uint64_t cases = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s (case %llu)\n", message,
                     static_cast<unsigned long long>(cases));
        std::exit(1);
    }
}

// Independent oracle: C++17 division truncates toward zero and remainder has
// the dividend's sign. Round that quotient away from zero only as needed;
// unlike production, this uses neither unsigned floor nor prebias/shifting.
template <unsigned Shift, unsigned Bits>
std::int32_t oracle(std::int64_t value) {
    constexpr auto divisor = std::int64_t{1} << Shift;
    constexpr auto half = divisor / 2;
    auto quotient = value / divisor;
    const auto remainder = value % divisor;
    const auto magnitude = remainder < 0 ? -remainder : remainder;
    if (magnitude > half || (magnitude == half && quotient % 2 != 0))
        quotient += value < 0 ? -1 : 1;
    constexpr auto low = -(std::int64_t{1} << (Bits - 1));
    constexpr auto high = (std::int64_t{1} << (Bits - 1)) - 1;
    return static_cast<std::int32_t>(quotient < low ? low : (quotient > high ? high : quotient));
}

template <unsigned Shift, unsigned Bits>
void test(Input input) {
    ++cases;
    constexpr auto maxValid = maximum - (std::int64_t{1} << (Shift - 1));
    check(input[0] <= maxValid && input[1] <= maxValid, "fixture respects prebias headroom");
    const auto saved = input;
    const Output expected{oracle<Shift, Bits>(input[0]), oracle<Shift, Bits>(input[1])};
    check(roundShiftEvenClampI64x2<Shift, Bits, IntegerTransferBackend::portable>(input) == expected,
          "portable equals independent division oracle");
    check(roundShiftEvenClampI64x2<Shift, Bits, IntegerTransferBackend::native>(input) == expected,
          "native equals independent division oracle");
    check(roundShiftEvenClampI64x2<Shift, Bits>(input) == expected, "default backend equals oracle");
    check(input == saved, "caller input unchanged");
    check(roundShiftEvenClampI64x2<Shift, Bits>({input[1], input[0]}) ==
              Output{expected[1], expected[0]}, "lanes independent and swappable");
}

std::uint64_t randomWord(std::uint64_t& state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

std::int64_t signedWord(std::uint64_t bits) {
    return bits > static_cast<std::uint64_t>(maximum)
        ? -1 - static_cast<std::int64_t>(~bits) : static_cast<std::int64_t>(bits);
}

template <unsigned Shift, unsigned Bits>
void combination() {
    static_assert(noexcept(roundShiftEvenClampI64x2<Shift, Bits>(Input{})), "no exceptions");
    constexpr auto unit = std::int64_t{1} << Shift;
    constexpr auto half = unit / 2;
    constexpr auto maxValid = maximum - half;
    const std::array<std::int64_t, 11> boundaries{
        minimum, minimum + 1, minimum + half, -unit, -half, 0, half, unit,
        maxValid - half, maxValid - 1, maxValid};
    for (const auto a : boundaries)
        for (const auto b : boundaries) test<Shift, Bits>({a, b});

    // All sign/parity combinations immediately below, at and above a tie.
    // Include both requested clamp boundaries and signed32 narrowing limits.
    constexpr auto low = -(std::int64_t{1} << (Bits - 1));
    constexpr auto high = (std::int64_t{1} << (Bits - 1)) - 1;
    const std::array<std::int64_t, 14> quotients{
        -2147483649LL, -2147483648LL, -3, -2, -1, 0, 1, 2,
        low - 1, low, high, high + 1, 2147483647LL, 2147483648LL};
    const std::array<std::int64_t, 9> offsets{
        -half - 1, -half, -half + 1, -1, 0, 1, half - 1, half, half + 1};
    for (const auto q : quotients) {
        if (q < minimum / unit || q > maxValid / unit) continue;
        const auto base = q * unit;
        for (const auto delta : offsets) {
            if ((delta < 0 && base < minimum - delta) ||
                (delta > 0 && base > maxValid - delta)) continue;
            test<Shift, Bits>({base + delta, maxValid});
        }
    }
    std::uint64_t state = 0x98f17cad426b053eULL ^ (Shift * 97 + Bits);
    for (unsigned i = 0; i < 1024; ++i) {
        auto a = signedWord(randomWord(state));
        auto b = signedWord(randomWord(state));
        if (a > maxValid) a = maxValid;
        if (b > maxValid) b = maxValid;
        test<Shift, Bits>({a, b});
    }
    if constexpr ((Shift == 1 || Shift == 2 || Shift == 7 || Shift == 16 ||
                   Shift == 22 || Shift == 31 || Shift == 32) &&
                  (Bits == 1 || Bits == 8 || Bits == 16 || Bits == 24 || Bits == 32)) {
        for (std::int64_t value = -4096; value <= 4096; ++value)
            test<Shift, Bits>({value, -value});
    }
}

template <unsigned Shift, unsigned Bits = 1>
void allWidths() {
    combination<Shift, Bits>();
    if constexpr (Bits < 32) allWidths<Shift, Bits + 1>();
}
template <unsigned Shift = 1>
void allShifts() {
    allWidths<Shift>();
    if constexpr (Shift < 32) allShifts<Shift + 1>();
}
} // namespace

int main() {
    allShifts();
    // Explicit wide-narrowing regression: plain non-saturating narrowing
    // would wrap these positive and negative values before the N-bit clamp.
    check(roundShiftEvenClampI64x2<22, 24>({std::int64_t{1} << 55, -(std::int64_t{1} << 55)}) ==
              Output{8388607, -8388608}, "saturating signed64 to signed32 narrowing");
    std::printf("integer transfer contracts passed: %llu cases, 1024 template combinations\n",
                static_cast<unsigned long long>(cases));
}
