// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>

namespace {
bool tracking = false;
std::uint64_t allocations = 0;
void check(bool value, const char* name) {
    if (!value) { std::fprintf(stderr, "FAIL %s\n", name); std::exit(1); }
}
}
void* operator new(std::size_t count) {
    if (tracking) ++allocations;
    if (auto* p = std::malloc(count ? count : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t count) { return ::operator new(count); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
#if defined(__cpp_sized_deallocation)
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
#endif

int main() {
    namespace rt = dsp_lab::runtime;
    using D = rt::AddressDirection;
    struct Case { std::uint32_t address; std::int32_t offset; D direction; std::uint32_t expected; };
    tracking = true;
    // Independent serial carry/borrow oracle, ordered from most to least
    // significant bit rather than using the implementation's bit reversal.
    const auto serial = [](std::uint32_t a, std::uint32_t n, bool subtract) {
        unsigned carry = 0; std::uint32_t result = 0;
        for (int bit = 23; bit >= 0; --bit) {
            const unsigned x = (a >> bit) & 1u, y = (n >> bit) & 1u;
            const unsigned digit = subtract ? x - y - carry : x + y + carry;
            result |= (digit & 1u) << bit;
            carry = subtract ? unsigned(x < y + carry) : (digit >> 1);
        }
        return result;
    };
    check(rt::advanceBitReversedAddress24(0, -0x800000, D::add) == 0x800000u, "reverse first");
    check(rt::advanceBitReversedAddress24(0x800000, -0x800000, D::add) == 0x400000u, "reverse next");
    check(!rt::advanceBitReversedAddress24(0x1000000, 0, D::add), "reverse address bound");
    check(!rt::advanceBitReversedAddress24(0, 0x800000, D::add), "reverse positive bound");
    check(!rt::advanceBitReversedAddress24(0, -0x800001, D::add), "reverse negative bound");
    check(!rt::advanceBitReversedAddress24(0, 0, static_cast<D>(77)), "reverse direction");
    std::uint32_t reverseRandom = 0x870087;
    for (unsigned i = 0; i < 262144; ++i) {
        reverseRandom = reverseRandom * 1664525u + 1013904223u;
        const auto a = reverseRandom & 0xffffffu;
        reverseRandom = reverseRandom * 1664525u + 1013904223u;
        const auto n = i < 24 ? 1u << i : reverseRandom & 0xffffffu;
        const auto signedN = n < 0x800000 ? std::int32_t(n) : std::int32_t(n) - 0x1000000;
        for (const auto direction : {D::add, D::subtract})
            check(rt::advanceBitReversedAddress24(a, signedN, direction) ==
                  serial(a, n, direction == D::subtract), "reverse serial recurrence");
    }
    const std::array<Case, 17> known{{
        {0x1005, 1, D::add, 0x1000}, {0x1000, 1, D::subtract, 0x1005},
        {0x1004, 8, D::add, 0x100c}, {0x1004, 13, D::add, 0x100b},
        {0x1000, 13, D::add, 0x1007}, {0, 13, D::subtract, 0xfffff9},
        {0, -13, D::add, 0xfffff9}, {0, -1, D::add, 5},
        {0, -1, D::subtract, 1}, {0x1000, 0, D::add, 0x1000},
        {0x1000, -0x800000, D::add, 0x801000},
        {0x1000, 0x7fffff, D::add, 0x800ff9},
        {0xfffffe, 1, D::add, 0xfffff9},
        {0xffffff, 1, D::add, 0xfffffa},
        {0xfffffc, 8, D::add, 4}, {0, 6, D::add, 0},
        {0, -6, D::add, 0}
    }};
    for (const auto& c : known) {
        const auto result = rt::advanceCircularAddress24(c.address, c.offset, {6, 7}, c.direction);
        check(result && *result == c.expected, "signed, aligned, neighbor and24-bit boundaries");
    }
    for (const auto policy : {rt::CircularAddress24{}, {1, 1}, {3, 1}, {8, 6},
                              {0x1000001, 0xffffff}, {6, 0x1ffffff}})
        check(!rt::advanceCircularAddress24(0, 1, policy, D::add), "invalid policy");
    check(!rt::advanceCircularAddress24(0x1000000, 1, {6, 7}, D::add), "address width");
    check(!rt::advanceCircularAddress24(0, -0x800001, {6, 7}, D::add), "negative offset width");
    check(!rt::advanceCircularAddress24(0, 0x800000, {6, 7}, D::add), "positive offset width");
    check(!rt::advanceCircularAddress24(0, 0, {6, 7}, static_cast<D>(2)), "direction");
    check(rt::advanceCircularAddress24(0xffffff, 1, {0x1000000, 0xffffff}, D::add) == 0,
          "maximum circular region");
    tracking = true;
    for (std::uint32_t length = 2; length <= 129; ++length) {
        std::uint32_t mask = 1;
        while (mask + 1 < length) mask = 2 * mask + 1;
        for (const auto candidate : {0u, 0x80000u, 0xffffffu}) {
            const auto base = candidate & ~mask;
            for (std::uint32_t i = 0; i < length; ++i) {
                const auto next = base + (i + 1) % length;
                const auto previous = base + (i + length - 1) % length;
                check(rt::advanceCircularAddress24(base + i, 1, {length, mask}, D::add) == next, "unit forward walk");
                check(rt::advanceCircularAddress24(base + i, 1, {length, mask}, D::subtract) == previous, "unit backward walk");
                check(rt::advanceCircularAddress24(base + i, -1, {length, mask}, D::add) == previous, "signed backward walk");
                check(rt::advanceCircularAddress24(base + i, -1, {length, mask}, D::subtract) == next, "signed forward walk");
            }
        }
    }
    using Mode = rt::Dsp56300AddressMode;
    const auto wide = rt::decodeDsp56300Modulo24(0x800001);
    check(wide && wide->mode == Mode::singleCorrection && wide->regionMask == 0xffff01 &&
          wide->correction == 0x800002, "full modifier finite propagation");
    check(rt::advanceDsp56300Address24(0x1004, 13, 5, D::add) == 0x100b,
          "decoded single correction preserves neighboring memory");
    check(rt::advanceDsp56300Address24(0x1004, 13, 0x8007, D::add) == 0x1001,
          "multiple wrap differs from one correction");
    check(rt::advanceDsp56300Address24(0, -0x800000, 0x8000, D::add) == 0x800000,
          "zero multiple mask executes reverse carry");
    check(!rt::decodeDsp56300Modulo24(0x1000000), "modifier width");
    check(!rt::advanceDsp56300Address24(0x1000000, 0, 0xffffff, D::add), "register address width");
    check(!rt::advanceDsp56300Address24(0, 0x800000, 0xffffff, D::add), "register displacement width");
    check(!rt::advanceDsp56300Address24(0, 0, 0xffffff, static_cast<D>(99)), "register direction");
    std::uint32_t registerRandom = 0x985099;
    for (unsigned trial = 0; trial < 262144; ++trial) {
        registerRandom = registerRandom * 1664525u + 1013904223u;
        const auto modifier = registerRandom & 0xffffffu;
        registerRandom = registerRandom * 1664525u + 1013904223u;
        const auto address = registerRandom & 0xffffffu;
        registerRandom = registerRandom * 1664525u + 1013904223u;
        const auto storedN = registerRandom & 0xffffffu;
        const auto n = storedN < 0x800000 ? std::int32_t(storedN) : std::int32_t(storedN) - 0x1000000;
        const auto low = modifier & 0xffffu;
        const auto multipleMask = low & 0x3fffu;
        for (const auto direction : {D::add, D::subtract}) {
            std::uint32_t expected = 0;
            if (low == 0xffffu) {
                const auto mathematical = std::int64_t(address) + (direction == D::add ? n : -std::int64_t(n));
                expected = std::uint32_t(mathematical) & 0xffffffu;
            } else if (!low || (low > 0x7fff && !multipleMask)) {
                expected = serial(address, storedN, direction == D::subtract);
            } else if (low > 0x7fff) {
                // Independent ordinary serial carry/borrow, retaining only the
                // selected result bits and preserving all other address bits.
                unsigned carry = 0; expected = address & ~multipleMask;
                for (unsigned bit = 0; bit < 24; ++bit) {
                    const auto x = ((address & multipleMask) >> bit) & 1u;
                    const auto y = (storedN >> bit) & 1u;
                    const auto digit = direction == D::add ? x + y + carry : x - y - carry;
                    if ((multipleMask >> bit) & 1u) expected |= (digit & 1u) << bit;
                    carry = direction == D::add ? digit >> 1 : unsigned(x < y + carry);
                }
            } else {
                std::uint32_t mask = 0;
                for (unsigned bit = 0; bit < 24; ++bit) if ((modifier >> bit) & 1u)
                    for (unsigned distance = 0; distance < 16 && distance <= bit; ++distance)
                        mask |= 1u << (bit - distance);
                const auto lower = address & ~mask;
                auto mathematical = std::int64_t(address) + (direction == D::add ? n : -std::int64_t(n));
                const auto correction = storedN & mask ? std::int64_t(modifier) + 1 : 0;
                if (mathematical < lower) mathematical += correction;
                if (mathematical > std::int64_t(lower) + modifier) mathematical -= correction;
                expected = std::uint32_t(mathematical) & 0xffffffu;
            }
            check(rt::advanceDsp56300Address24(address, n, modifier, direction) == expected,
                  "full register mode and serial carry oracle");
        }
    }
    rt::FixedWriteJournal<std::int32_t, std::uint32_t, 4> writes;
    std::array<std::int32_t, 3> memory{{17, 19, 23}};
    check(writes.size() == 0 && !writes.latest(1) && !writes.at(0), "empty journal has no fabricated memory");
    check(writes.stage(1, 0) && writes.latest(1) == 0 && memory[1] == 19, "stage zero without publication");
    check(writes.stage(2, -27) && writes.stage(1, 31), "ordered aliases");
    check(writes.latest(1) == 31 && writes.at(0)->value == 0, "latest forwards while order retained");
    auto independent = writes;
    writes.clear();
    check(!writes.latest(1) && independent.latest(1) == 31 && memory[1] == 19, "copy and discard isolation");
    check(independent.stage(0, 37) && !independent.stage(1, 41), "capacity failure is atomic");
    check(independent.size() == 4 && independent.latest(1) == 31 && !independent.at(4), "overflow preserves transaction");
    // Backing ownership, complete validation and publication belong to caller.
    for (std::size_t i = 0; i < independent.size(); ++i)
        check(independent.at(i)->address < memory.size(), "validate complete write set");
    for (std::size_t i = 0; i < independent.size(); ++i) {
        const auto& entry = *independent.at(i); memory[entry.address] = entry.value;
    }
    check(memory == std::array<std::int32_t, 3>{{37, 31, -27}}, "explicit ordered publication");
    for (unsigned i = 0; i < 4096; ++i) {
        writes.clear();
        check(writes.stage(i, std::int32_t(i)) && writes.latest(i) == std::int32_t(i), "continued staging");
    }
    rt::LatestWriteJournal<std::int32_t, std::uint32_t, 17> image;
    std::array<std::int32_t, 17> model{};
    std::array<bool, 17> present{};
    std::uint32_t sequence = 173;
    for (unsigned i = 0; i < 100000; ++i) {
        sequence = sequence * 1664525u + 1013904223u;
        const auto address = sequence % 17;
        const auto signedIndex = std::int32_t(i);
        const auto value = i % 2 ? signedIndex : -signedIndex;
        check(image.stage(address, value), "overwrites do not exhaust distinct-address capacity");
        present[address] = true; model[address] = value;
        for (unsigned j = 0; j < 17; ++j)
            check(image.latest(j) == (present[j] ? std::optional<std::int32_t>{model[j]} : std::nullopt),
                  "coalesced forwarding equals sequential RAM stores");
    }
    check(image.size() == 17 && !image.stage(99, 1), "new-address failure at full image is atomic");
    check(image.stage(0, 0) && image.latest(0) == 0 && image.size() == 17,
          "staged zero overwrite succeeds even at capacity");
    model[0] = 0;
    std::array<std::int32_t, 17> published{};
    for (unsigned i = 0; i < image.size(); ++i) {
        const auto* e = image.at(i);check(e && e->address < published.size(), "coalesced image entries");
        published[e->address] = e->value;
        for (unsigned j = 0; j < i; ++j) check(image.at(j)->address != e->address, "one entry per physical key");
    }
    check(published == model && !image.at(17), "coalesced commit equals sequential final RAM");
    auto copiedImage = image;image.clear();
    check(!image.size() && !image.latest(0) && copiedImage.size() == 17 && copiedImage.latest(0) == 0,
          "coalesced copies and rollback own independent images");
    rt::LatestWriteJournal<std::int32_t, std::uint32_t, 2> order;
    check(order.stage(8, 1) && order.stage(4, 2) && order.stage(8, 3) &&
          order.at(0)->address == 8 && order.at(0)->value == 3 && order.at(1)->address == 4,
          "coalesced iteration preserves first-insertion order");
    rt::FixedWriteJournal<std::int32_t, std::int32_t, 17> serialWrites;
    rt::IndexedWriteJournal<std::int32_t, std::int32_t, 17> indexed;
    // Multiples of 35 collide in the 2*17+1 bucket index, including signed
    // keys and wraparound probes. Duplicates remain actual ordered events.
    for (unsigned turn = 0; turn < 1000; ++turn) {
        serialWrites.clear(); indexed.clear();
        for (unsigned i = 0; i < 20; ++i) {
            sequence = sequence * 1664525u + 1013904223u;
            const auto address = (std::int32_t(sequence % 9) - 4) * 35 + 34;
            const auto value = std::int32_t(i) - std::int32_t(turn);
            check(serialWrites.stage(address, value) == indexed.stage(address, value),
                  "indexed ordered capacity exactly preserves serial event admission");
            for (int key = -6; key <= 6; ++key)
                check(serialWrites.latest(key * 35 + 34) == indexed.latest(key * 35 + 34),
                      "indexed signed collision lookup equals reverse sequential search");
            check(serialWrites.size() == indexed.size(), "indexed ordered duplicate count");
            for (unsigned j = 0; j < serialWrites.size(); ++j)
                check(serialWrites.at(j)->address == indexed.at(j)->address &&
                      serialWrites.at(j)->value == indexed.at(j)->value,
                      "indexed publication retains every event in original order");
        }
        auto independentIndex = indexed;
        indexed.clear();
        check(!indexed.latest(34) && !indexed.size() && independentIndex.size() == 17,
              "indexed copies and clear own independent lookup state");
        for (unsigned j = 0; j < serialWrites.size(); ++j)
            check(serialWrites.latest(serialWrites.at(j)->address) == independentIndex.latest(serialWrites.at(j)->address),
                  "copied index refers only to its copied entries");
    }
    rt::IndexedWriteJournal<int, unsigned, 1> singleton;
    check(singleton.stage(0, 0) && singleton.latest(0) == 0 &&
          !singleton.stage(0, 7) && singleton.latest(0) == 0 && !singleton.latest(3),
          "indexed ordered single-entry zero/full collision failure");
    tracking = false;
    check(allocations == 0, "no processing allocation");
    std::puts("PASS masked circular addressing and bounded write journal contracts");
}
