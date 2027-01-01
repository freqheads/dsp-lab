// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_memory.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>

namespace {
bool tracking = false;
std::uint64_t allocations = 0, checks = 0, histories = 0;
void check(bool value, const char* name) {
    ++checks;
    if (!value) { std::fprintf(stderr, "FAIL %s\n", name); std::exit(1); }
}
template<class Word, class Address> struct Entry { Address address; Word value; };
template<class Word, class Address, std::size_t Capacity>
void verify(const dsp_lab::runtime::FixedWriteJournal<Word, Address, Capacity>& actual,
            const Entry<Word, Address>* expected, std::size_t count) {
    check(actual.size() == count, "ordered count");
    check(actual.at(count) == nullptr, "end bound");
    check(actual.at(std::numeric_limits<std::size_t>::max()) == nullptr, "wide index");
    for (std::size_t i = 0; i < count; ++i) {
        const auto* entry = actual.at(i);
        check(entry && entry->address == expected[i].address &&
              entry->value == expected[i].value, "ordered entry");
        // Forward scanning independently selects the newest equal address.
        auto latest = expected[i].value;
        for (std::size_t j = i + 1; j < count; ++j)
            if (expected[j].address == expected[i].address) latest = expected[j].value;
        check(actual.latest(expected[i].address) == latest, "newest duplicate");
    }
}
template<class Word, class Address, std::size_t Capacity>
void selfCases() {
    using Journal = dsp_lab::runtime::FixedWriteJournal<Word, Address, Capacity>;
    for (std::size_t count = 0; count <= Capacity; ++count) {
        Journal journal;
        std::array<Entry<Word, Address>, Capacity * 2> expected{};
        for (std::size_t i = 0; i < count; ++i) {
            expected[i] = {Address(i % 3), i % 2 ? Word(0) : Word(17)};
            check(journal.stage(expected[i].address, expected[i].value), "self seed");
            expected[count + i] = expected[i];
        }
        const bool fits = count * 2 <= Capacity;
        check(journal.append(journal) == fits, "self snapshot result");
        verify(journal, expected.data(), fits ? count * 2 : count);
        ++histories;
    }
}
template<class Word, class Address, std::size_t Destination, std::size_t Source>
void pairCases() {
    using Journal = dsp_lab::runtime::FixedWriteJournal<Word, Address, Destination>;
    using Input = dsp_lab::runtime::FixedWriteJournal<Word, Address, Source>;
    static_assert(noexcept(std::declval<Journal&>().append(std::declval<const Input&>())));
    for (std::size_t prefix = 0; prefix <= Destination; ++prefix)
        for (std::size_t incoming = 0; incoming <= Source; ++incoming)
            for (unsigned pattern = 0; pattern < 4; ++pattern) {
                Journal actual;
                Input source;
                std::array<Entry<Word, Address>, Destination + Source> sequence{};
                std::array<Entry<Word, Address>, Source> input{};
                for (std::size_t i = 0; i < prefix + incoming; ++i) {
                    const Address address = pattern == 0 ? Address(0) :
                        pattern == 1 ? Address(i % 3) :
                        pattern == 2 ? Address(i) : std::numeric_limits<Address>::max();
                    const Word value = i % 3 == 0 ? Word(0) :
                        i % 3 == 1 ? std::numeric_limits<Word>::min() :
                                     std::numeric_limits<Word>::max();
                    sequence[i] = {address, value};
                    if (i < prefix) check(actual.stage(address, value), "prefix seed");
                    else {
                        input[i - prefix] = {address, value};
                        check(source.stage(address, value), "source seed");
                    }
                }
                const bool fits = prefix + incoming <= Destination;
                check(actual.append(source) == fits, "whole sequence capacity");
                verify(actual, sequence.data(), fits ? prefix + incoming : prefix);
                verify(source, input.data(), incoming);
                const auto unchanged = actual;
                source.clear();
                check(source.stage(Address(91), Word(42)), "independent source edit");
                verify(actual, sequence.data(), fits ? prefix + incoming : prefix);
                actual.clear();
                verify(unchanged, sequence.data(), fits ? prefix + incoming : prefix);
                ++histories;
            }
    selfCases<Word, Address, Destination>();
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
    tracking = true;
    pairCases<std::int32_t, std::uint32_t, 1, 1>();
    pairCases<std::int32_t, std::uint32_t, 1, 9>();
    pairCases<std::int32_t, std::uint32_t, 2, 3>();
    pairCases<std::int32_t, std::uint32_t, 3, 2>();
    pairCases<std::int32_t, std::uint32_t, 4, 8>();
    pairCases<std::int32_t, std::uint32_t, 8, 4>();
    pairCases<std::int32_t, std::uint32_t, 9, 9>();
    pairCases<std::uint8_t, std::int64_t, 9, 5>();
    pairCases<std::int64_t, std::uint8_t, 5, 9>();
    // A larger history preserves every write, rather than only latest values.
    using Small = dsp_lab::runtime::FixedWriteJournal<std::int32_t, unsigned, 512>;
    using Large = dsp_lab::runtime::FixedWriteJournal<std::int32_t, unsigned, 16384>;
    Small source;
    Large destination;
    for (unsigned i = 0; i < 512; ++i)
        check(source.stage(i % 31, std::int32_t(i)), "large seed");
    for (unsigned repeat = 0; repeat < 32; ++repeat)
        check(destination.append(source), "large exact fit append");
    check(destination.size() == 16384, "large full count");
    for (unsigned i = 0; i < 16384; ++i) {
        const auto* entry = destination.at(i);
        check(entry && entry->address == (i % 512) % 31 &&
              entry->value == std::int32_t(i % 512), "large complete ordered history");
    }
    const auto before = destination;
    check(!destination.append(source), "large whole failure");
    check(!destination.append(destination), "full self failure");
    source.clear();
    check(destination.append(source), "full plus empty success");
    for (unsigned i = 0; i < 16384; ++i)
        check(destination.at(i)->address == before.at(i)->address &&
              destination.at(i)->value == before.at(i)->value, "large failure unchanged");
    check(allocations == 0, "zero allocations");
    tracking = false;
    std::printf("PASS atomic cross-capacity journal append histories=%llu checks=%llu allocations=%llu\n",
        static_cast<unsigned long long>(histories), static_cast<unsigned long long>(checks),
        static_cast<unsigned long long>(allocations));
}
