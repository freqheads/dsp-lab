// Portable integer contracts. The independent oracle uses signed division,
// only with positive, representable divisors; no negative signed shifts.
#include <dsp_lab/words.hpp>
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <utility>

namespace {
constexpr auto minimum = std::numeric_limits<std::int64_t>::min();
constexpr auto maximum = std::numeric_limits<std::int64_t>::max();
constexpr auto largestShift = std::numeric_limits<unsigned>::max();

static_assert(dsp_lab::floor_shift_right<0>(minimum) == minimum, "zero is identity");
static_assert(dsp_lab::floor_shift_right<1>(minimum) == minimum / 2, "minimum input");
static_assert(dsp_lab::floor_shift_right<1>(-3) == -2, "negative rounds down");
static_assert(dsp_lab::floor_shift_right<63>(minimum) == -1, "sign endpoint");
static_assert(dsp_lab::floor_shift_right<64>(maximum) == 0, "full width is defined");
static_assert(dsp_lab::floor_shift_right<largestShift>(-1) == -1, "large shift");
static_assert(dsp_lab::floor_shift_right(-3, 1) == -2, "dynamic constexpr");
static_assert(noexcept(dsp_lab::floor_shift_right(0, 0)), "dynamic cannot throw");
static_assert(noexcept(dsp_lab::floor_shift_right<0>(0)), "template cannot throw");

// Independent literal endpoint expectations; do not obtain these from the
// division oracle or repeat the implementation's high-count branch.
static_assert(dsp_lab::floor_shift_right<0>(-1) == -1, "negative identity");
static_assert(dsp_lab::floor_shift_right<62>(minimum) == -2, "minimum / 2^62");
static_assert(dsp_lab::floor_shift_right<62>(maximum) == 1, "maximum / 2^62");
static_assert(dsp_lab::floor_shift_right<63>(minimum + 1) == -1, "negative high shift");
static_assert(dsp_lab::floor_shift_right<63>(-1) == -1, "negative unit high shift");
static_assert(dsp_lab::floor_shift_right<63>(0) == 0, "zero high shift");
static_assert(dsp_lab::floor_shift_right<63>(maximum) == 0, "positive high shift");
static_assert(dsp_lab::floor_shift_right<64>(minimum) == -1, "minimum full width");
static_assert(dsp_lab::floor_shift_right<largestShift>(minimum) == -1, "minimum largest count");
static_assert(dsp_lab::floor_shift_right<largestShift>(maximum) == 0, "maximum largest count");

std::int64_t oracle(std::int64_t value, unsigned shift) {
    if (shift >= 63) return value < 0 ? -1 : 0;
    const auto divisor = static_cast<std::int64_t>(std::uint64_t{1} << shift);
    const auto quotient = value / divisor;
    return quotient - (value % divisor < 0 ? 1 : 0);
}

template<std::size_t... Shifts>
bool constants(std::int64_t value, std::index_sequence<Shifts...>) {
    return ((dsp_lab::floor_shift_right<static_cast<unsigned>(Shifts)>(value) ==
             oracle(value, static_cast<unsigned>(Shifts))) && ...);
}

std::uint64_t checks = 0;
bool check(std::int64_t value) {
    for (unsigned shift = 0; shift != 72; ++shift) {
        ++checks;
        if (dsp_lab::floor_shift_right(value, shift) != oracle(value, shift)) {
            std::cerr << "dynamic mismatch: value=" << value << " shift=" << shift << '\n';
            return false;
        }
    }
    ++checks;
    if (dsp_lab::floor_shift_right(value, largestShift) != oracle(value, largestShift))
        return false;
    return constants(value, std::make_index_sequence<72>{}) &&
        dsp_lab::floor_shift_right<largestShift>(value) == oracle(value, largestShift);
}
} // namespace

int main() {
    const std::array<std::int64_t, 14> edges{{minimum, minimum + 1, minimum + 2,
        -maximum, -65537, -3, -2, -1, 0, 1, 2, 3, maximum - 1, maximum}};
    for (const auto value : edges) if (!check(value)) return 1;
    // Exact powers and residues on both sides of each positive/negative boundary.
    for (unsigned bit = 0; bit != 63; ++bit) {
        const auto power = static_cast<std::int64_t>(std::uint64_t{1} << bit);
        for (std::int64_t delta = -2; delta != 3; ++delta)
            if (!check(power + delta) || !check(-power + delta)) return 2;
    }
    for (std::int64_t value = -65537; value != 65538; ++value)
        if (!check(value)) return 3;
    // Unsigned PRNG overflow is defined. Form signed samples through two
    // representable halves instead of an out-of-range unsigned-to-signed cast.
    std::uint64_t state = 0x1f7bead92c430658ULL;
    for (unsigned i = 0; i != 100000; ++i) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        const auto magnitude = static_cast<std::int64_t>(state >> 1);
        const auto value = state & 1 ? -1 - magnitude : magnitude;
        if (!check(value)) return 4;
    }
    // Deliberately wrong truncation must fail the floor contract.
    if (std::int64_t{-3} / 2 == oracle(-3, 1)) return 5;
    std::cout << "portable floor-shift contracts passed; dynamic_checks=" << checks
              << "; template_shifts=0..71,UINT_MAX; negative_control=detected\n";
}
