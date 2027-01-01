// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_word_bits.hpp>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <random>

namespace r = dsp_lab::runtime;
namespace { unsigned allocations = 0; }
void* operator new(std::size_t n) {
    ++allocations;
    if (auto* p = std::malloc(n)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int main() {
    static_assert(noexcept(r::setDsp56300Word24Bit({0, 0}, 0)), "noexcept");
    std::uint64_t checks = 0;
    const auto beforeAllocations = allocations;
    // Contrasting old data/C values, all CCR histories, every bit and all
    // remaining status fields set/clear. N/Z/E/U/V/L/S must never be classified.
    for (unsigned bit = 0; bit < 24; ++bit) for (unsigned ccr = 0; ccr < 256; ++ccr) {
        const auto mask = std::uint32_t{1} << bit;
        for (const unsigned upper : {0u, 0xffff00u}) for (const auto word :
                std::array<std::uint32_t, 4>{{0, mask, 0xffffffu ^ mask, 0xffffffu}}) {
            const r::Dsp56300Word24 before{word, upper | ccr};
            const auto result = r::setDsp56300Word24Bit(before, bit);
            checks += 4;
            if (!result || result->word != (word | mask) ||
                ((result->status ^ before.status) & 0xfffffeu) ||
                (result->status & 1u) != ((word & mask) ? 1u : 0u)) return 1;
            const auto repeated = r::setDsp56300Word24Bit(*result, bit);
            checks += 3;
            if (!repeated || repeated->word != result->word ||
                repeated->status != (result->status | 1u)) return 2;
        }
    }
    const auto low = r::setDsp56300Word24Bit({0, 0xffffff}, 0);
    const auto high = r::setDsp56300Word24Bit({0, 0}, 23);
    const auto set = r::setDsp56300Word24Bit({0x800000, 0x123456}, 23);
    checks += 6;
    if (!low || low->word != 1 || low->status != 0xfffffe ||
        !high || high->word != 0x800000 || high->status ||
        !set || set->word != 0x800000 || set->status != 0x123457) return 3;
    std::mt19937 rng(0x563b5e7u);
    for (unsigned test = 0; test < 20000; ++test) {
        const r::Dsp56300Word24 before{std::uint32_t(rng()) & 0xffffffu, std::uint32_t(rng()) & 0xffffffu};
        const unsigned bit = rng() % 24;
        const auto after = r::setDsp56300Word24Bit(before, bit);
        checks += 4;
        if (!after || after->word != (before.word | (1u << bit)) ||
            (after->status & 1u) != ((before.word >> bit) & 1u) ||
            (after->status & 0xfffffeu) != (before.status & 0xfffffeu)) return 4;
    }
    for (const auto bad : std::array<r::Dsp56300Word24, 3>{{
            {0x1000000, 0}, {0, 0x1000000}, {0xffffffffu, 0xffffffffu}}}) {
        ++checks;
        if (r::setDsp56300Word24Bit(bad, 0)) return 5;
    }
    for (unsigned bit : {24u, 31u, 32u, 255u, 0xffffffffu}) {
        ++checks;
        if (r::setDsp56300Word24Bit({0, 0}, bit)) return 6;
    }
    if (allocations != beforeAllocations) return 7;
    std::cout << "PASS raw24 bit-set contracts checks=" << checks
              << " all24positions/all256CCR/preservedFullStatus/oldDataCarry"
                 "/repeatedSet/widthRejection/noAllocation=1\n";
}
