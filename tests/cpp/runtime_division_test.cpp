// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>

namespace rt = dsp_lab::runtime;
using State = rt::NonRestoringDivision56State;
static void check(bool value, const char* name) {
    if (!value) { std::fprintf(stderr, "FAIL %s\n", name); std::exit(1); }
}
static bool same(const State& a, const State& b) {
    return a.accumulator == b.accumulator && a.carry == b.carry &&
        a.overflow == b.overflow && a.stickyOverflow == b.stickyOverflow;
}
// Independent two-limb model: shift the low24/high32 register pair and
// add/subtract the signed divisor in the high limb only.
static State limbModel(State s, std::int32_t divisor, unsigned count) {
    auto high = std::uint32_t(s.accumulator >> 24);
    auto low = std::uint32_t(s.accumulator & 0xffffff);
    for (unsigned i = 0; i < count; ++i) {
        const bool negative = (high & 0x80000000u) != 0;
        high = (high << 1) | (low >> 23);
        low = ((low << 1) | unsigned(s.carry)) & 0xffffff;
        s.overflow = ((high & 0x80000000u) != 0) != negative;
        s.stickyOverflow |= s.overflow;
        high = negative != (divisor < 0)
            ? high + std::uint32_t(divisor) : high - std::uint32_t(divisor);
        s.carry = (high & 0x80000000u) == 0;
    }
    s.accumulator = (std::uint64_t(high) << 24) | low;
    return s;
}
int main() {
    constexpr std::uint64_t mask = (std::uint64_t{1} << 56) - 1;
    struct Known { std::uint64_t input; std::int32_t divisor; unsigned steps; std::uint64_t output; bool carry; };
    const std::array<Known, 8> known{{
        {0, 0, 1, 0, true}, {0, 1, 1, 0xffffffff000000, false},
        {0, -1, 1, 0xffffffff000000, false},
        {0x40000000000000, 0, 1, 0x80000000000000, false},
        {0xc000, 0x400, 12, 0xfffffc0c000000, false},
        {0, 0x400, 12, 0xfffffc00000000, false},
        {0x3ffffffff, 0x400, 12, 0x3fffff7ff, true},
        {0x1000, 0, 12, 0x10007ff, true}
    }};
    for (const auto& k : known) {
        const auto out = rt::nonRestoringDivide56x24({k.input, false, false, false}, k.divisor, k.steps);
        check(bool(out) && out->accumulator == k.output && out->carry == k.carry, "known raw recurrence");
    }
    const State overflow{0x40000000000000, false, false, false};
    const auto flagged = rt::nonRestoringDivide56x24(overflow, 0);
    check(flagged && flagged->overflow && flagged->stickyOverflow, "shift overflow and sticky flag");
    const auto continued = rt::nonRestoringDivide56x24(*flagged, 0, 3);
    check(continued && !continued->overflow && continued->stickyOverflow, "last versus sticky overflow");
    std::mt19937_64 rng(0x56300325);
    const std::array<std::int32_t, 9> edges{{-8388608,-8388607,-1024,-1,0,1,1024,8388606,8388607}};
    for (unsigned i = 0; i < 262144; ++i) {
        const State in{rng() & mask, bool(rng() & 1), bool(rng() & 1), bool(rng() & 1)};
        const auto bits = std::uint32_t(rng() & 0xffffff);
        const auto divisor = i % 2 ? edges[(i / 2) % edges.size()]
            : (bits < 0x800000 ? std::int32_t(bits) : std::int32_t(bits) - 0x1000000);
        const unsigned steps = i % 57;
        const auto expected = limbModel(in, divisor, steps);
        const auto out = rt::nonRestoringDivide56x24(in, divisor, steps);
        check(out && same(*out, expected), "independent limb model");
        const unsigned split = steps / 2;
        const auto first = rt::nonRestoringDivide56x24(in, divisor, split);
        const auto second = rt::nonRestoringDivide56x24(*first, divisor, steps - split);
        check(second && same(*out, *second), "chunk and retained flag identity");
    }
    const State original{123, true, true, true};
    check(!rt::nonRestoringDivide56x24(original, 8388608), "positive divisor bounds");
    check(!rt::nonRestoringDivide56x24(original, -8388609), "negative divisor bounds");
    check(!rt::nonRestoringDivide56x24(original, 1, 57), "step bounds");
    check(!rt::nonRestoringDivide56x24({mask+1,false,false,false}, 1), "raw accumulator bounds");
    check(same(original, *rt::nonRestoringDivide56x24(original, 0, 0)), "zero-step identity");
    std::puts("PASS non-restoring raw56 division, carry/overflow, limb oracle and retained steps");
}
