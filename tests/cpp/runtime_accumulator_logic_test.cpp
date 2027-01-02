// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_accumulator_logic.hpp>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <new>
#include <random>
#include <type_traits>

static bool forbidAllocation = false;
void* operator new(std::size_t size) {
    if (forbidAllocation) std::abort();
    if (auto* pointer = std::malloc(size ? size : 1)) return pointer;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
#if defined(__cpp_sized_deallocation)
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }
#endif
namespace rt = dsp_lab::runtime;
using Value = rt::Dsp56300Accumulator56;

int main() {
    static_assert(noexcept(rt::andDsp56300Accumulator56(Value{}, 0)));
    static_assert(noexcept(rt::logicalShiftLeftOneDsp56300Accumulator24(Value{})));
    static_assert(noexcept(rt::logicalShiftRightOneDsp56300Accumulator24(Value{})));
    static_assert(std::is_trivially_copyable_v<Value>);
    // Literal controls distinguish the middle-word N/Z rules from raw56
    // sign/zero, and prove that fraction, extension and incoming S/L/E/U/C
    // are independent of the logical result.
    struct Witness { Value input; unsigned operand; Value expected; };
    constexpr std::array<Witness, 8> witnesses{{
        {{0xababcdef012345ULL, 0x8880ffu}, 0x0f0000u,
            {0xab0b0000012345ULL, 0x8880f1u}},
        {{0x80000000000001ULL, 0x31u}, 0xffffffu,
            {0x80000000000001ULL, 0x35u}},
        {{0x00800000000000ULL, 0x75u}, 0xffffffu,
            {0x00800000000000ULL, 0x79u}},
        {{0xff800000ffffffULL, 0x8fu}, 0,
            {0xff000000ffffffULL, 0x85u}},
        {{0x007fffff123456ULL, 0x83u}, 0x800000u,
            {0x00000000123456ULL, 0x85u}},
        {{0x80000000000000ULL, 0x0fu}, 0xffffffu,
            {0x80000000000000ULL, 0x05u}},
        {{0x00000000000001ULL, 0x00u}, 0xffffffu,
            {0x00000000000001ULL, 0x04u}},
        {{0xfff00000abcdefULL, 0x2000ffu}, 0x0f0000u,
            {0xff000000abcdefULL, 0x2000f5u}}
    }};
    for (const auto& row : witnesses) {
        const auto result = rt::andDsp56300Accumulator56(row.input, row.operand);
        assert(result && result->accumulator == row.expected.accumulator &&
            result->status == row.expected.status);
    }
    struct ShiftWitness { Value input, left, right; };
    constexpr std::array<ShiftWitness, 6> shifts{{
        {{0xababcdef012345ULL, 0x8880ffu},
            {0xab579bde012345ULL, 0x8880f1u}, {0xab55e6f7012345ULL, 0x8880f1u}},
        {{0x80000000000001ULL, 0x31u},
            {0x80000000000001ULL, 0x34u}, {0x80000000000001ULL, 0x34u}},
        {{0x00800000000000ULL, 0x75u},
            {0, 0x75u}, {0x00400000000000ULL, 0x70u}},
        {{0xff800001abcdefULL, 0x02u},
            {0xff000002abcdefULL, 0x01u}, {0xff400000abcdefULL, 0x01u}},
        {{0x00400000000000ULL, 0x01u},
            {0x00800000000000ULL, 0x08u}, {0x00200000000000ULL, 0}},
        {{0xff000001112233ULL, 0x02u},
            {0xff000002112233ULL, 0}, {0xff000000112233ULL, 0x05u}}
    }};
    for (const auto& row : shifts) {
        const auto left = rt::logicalShiftLeftOneDsp56300Accumulator24(row.input);
        const auto right = rt::logicalShiftRightOneDsp56300Accumulator24(row.input);
        assert(left && left->accumulator == row.left.accumulator && left->status == row.left.status);
        assert(right && right->accumulator == row.right.accumulator && right->status == row.right.status);
    }
    constexpr std::array<unsigned, 16> words{{
        0, 1, 0x7f, 0x80, 0xff, 0x100, 0xffff, 0x10000,
        0x0f0000, 0x700000, 0x7fffff, 0x800000, 0x800001,
        0xaaaaaa, 0x555555, 0xffffff}};
    std::mt19937_64 random(0x56300a1d34ULL);
    std::uint64_t cases = 0;
    forbidAllocation = true;
    for (unsigned scaling : {0u, 0x400u, 0x800u})
    for (unsigned rounding : {0u, 0x200000u})
    for (unsigned upper : {0u, 0x888000u, 0x2000u, 0x88a000u})
    for (unsigned ccr = 0; ccr < 256; ++ccr)
    for (unsigned word : words)
    for (unsigned operand : words) {
        const Value actual{(random() & 0xff000000ffffffULL) |
            (std::uint64_t(word) << 24), scaling | rounding | upper | ccr};
        const auto before = actual;
        const auto result = rt::andDsp56300Accumulator56(actual, operand);
        assert(result);
        // Independent word decomposition uses integer division/remainder.
        // The expected N/Z are explicitly independent of extension/fraction.
        const auto oldMiddle = (actual.accumulator / 0x1000000ULL) % 0x1000000ULL;
        const auto expectedWord = oldMiddle & operand;
        const auto expectedBits = (actual.accumulator / 0x1000000000000ULL) *
            0x1000000000000ULL + expectedWord * 0x1000000ULL +
            actual.accumulator % 0x1000000ULL;
        assert(result->accumulator == expectedBits);
        assert(bool(result->status & 8u) == (expectedWord >= 0x800000u));
        assert(bool(result->status & 4u) == (expectedWord == 0));
        assert(!(result->status & 2u));
        assert((result->status & ~0x0eu) == (actual.status & ~0x0eu));
        assert(actual.accumulator == before.accumulator && actual.status == before.status);
        assert(result->accumulator <= 0xffffffffffffffULL);
        const auto left = rt::logicalShiftLeftOneDsp56300Accumulator24(actual);
        const auto right = rt::logicalShiftRightOneDsp56300Accumulator24(actual);
        assert(left && right);
        const auto leftWord = (oldMiddle * 2) % 0x1000000ULL;
        const auto rightWord = oldMiddle / 2;
        const auto preserved = actual.accumulator - oldMiddle * 0x1000000ULL;
        assert(left->accumulator == preserved + leftWord * 0x1000000ULL);
        assert(right->accumulator == preserved + rightWord * 0x1000000ULL);
        assert(bool(left->status & 1u) == (oldMiddle >= 0x800000u));
        assert(bool(right->status & 1u) == ((oldMiddle % 2) != 0));
        assert(bool(left->status & 8u) == (leftWord >= 0x800000u));
        assert(!(right->status & 8u));
        assert(bool(left->status & 4u) == (leftWord == 0));
        assert(bool(right->status & 4u) == (rightWord == 0));
        assert(!(left->status & 2u) && !(right->status & 2u));
        assert((left->status & ~0x0fu) == (actual.status & ~0x0fu));
        assert((right->status & ~0x0fu) == (actual.status & ~0x0fu));
        ++cases;
    }
    const Value valid{0xababcdef012345ULL, 0x8880ffu};
    assert(!rt::andDsp56300Accumulator56(valid, 0x1000000u));
    assert(!rt::andDsp56300Accumulator56(valid, 0xffffffffu));
    assert(!rt::andDsp56300Accumulator56({0x100000000000000ULL, 0}, 0));
    assert(!rt::andDsp56300Accumulator56({0, 0x1000000u}, 0));
    for (unsigned mode : {0x4000u, 0x20000u, 0x100000u, 0xc00u})
        assert(!rt::andDsp56300Accumulator56({0, mode}, 0));
    for (const auto bad : {Value{0x100000000000000ULL, 0}, Value{0, 0x1000000u},
             Value{0, 0x4000}, Value{0, 0x20000}, Value{0, 0x100000}, Value{0, 0xc00}}) {
        assert(!rt::logicalShiftLeftOneDsp56300Accumulator24(bad));
        assert(!rt::logicalShiftRightOneDsp56300Accumulator24(bad));
    }
    forbidAllocation = false;
    std::printf("PASS raw56 accumulator logical contracts cases=%llu "
        "literal_middle_word_NZV/fullSR/scaling012/RM01/unchanged_extension_fraction/"
        "onebitLogicalLeftRight/unchanged_input/noalloc/invalid_fields=1\n",
        static_cast<unsigned long long>(cases));
}
