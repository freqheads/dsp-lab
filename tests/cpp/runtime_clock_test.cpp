// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <type_traits>

namespace {
std::uint64_t allocations = 0, cases = 0;
using dsp_lab::runtime::FrameLocation;
using dsp_lab::runtime::IntegerRateFrameMapper;
constexpr auto umax = std::numeric_limits<std::uint64_t>::max();
constexpr auto imax = std::numeric_limits<std::int64_t>::max();
constexpr auto imin = std::numeric_limits<std::int64_t>::min();

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s (case %llu)\n", message,
                     static_cast<unsigned long long>(cases));
        std::exit(1);
    }
}

void smallOracle(std::uint32_t source, std::uint32_t target,
                 std::uint64_t frame, std::uint64_t offset) {
    ++cases;
    IntegerRateFrameMapper mapper;
    check(mapper.configure(source, target), "positive rates configure");
    // Independent full-product oracle. These fixtures are deliberately small
    // enough that multiplication fits signed64 before floor division.
    const auto product = frame * target;
    const auto expectedCeil = product / source + std::uint64_t(product % source != 0);
    std::uint64_t ceiling = 0;
    check(mapper.ceil(frame, ceiling) && ceiling == expectedCeil, "full-product event ceiling");
    const auto signedProduct = (static_cast<std::int64_t>(frame) -
                                static_cast<std::int64_t>(offset)) * target;
    auto whole = signedProduct / source;
    auto remainder = signedProduct % source;
    if (remainder < 0) { --whole; remainder += source; }
    FrameLocation location;
    check(mapper.locate(frame, offset, location), "small coordinate exists");
    check(location.frame == whole, "full-product signed floor");
    check(location.fraction == double(remainder) / double(source), "rational fraction");
    check(location.fraction >= 0 && location.fraction < 1, "fraction range");
    check(mapper.sourceRate() == source && mapper.targetRate() == target, "configured rates retained");
}

void failure(IntegerRateFrameMapper& mapper, std::uint64_t frame,
             std::uint64_t offset, bool ceilingFails, bool locationFails) {
    ++cases;
    std::uint64_t ceiling = 917;
    FrameLocation location{113, .25};
    check(mapper.ceil(frame, ceiling) != ceilingFails, "declared ceiling failure");
    check(mapper.locate(frame, offset, location) != locationFails, "declared location failure");
    if (ceilingFails) check(ceiling == 917, "failed ceiling leaves output unchanged");
    if (locationFails) check(location.frame == 113 && location.fraction == .25,
                             "failed locate leaves output unchanged");
}

void contracts() {
    static_assert(std::is_trivially_copyable<IntegerRateFrameMapper>::value, "plain explicit configuration");
    static_assert(noexcept(IntegerRateFrameMapper{}.configure(1, 1)), "no exceptions");
    IntegerRateFrameMapper mapper;
    std::uint64_t value = 0;
    FrameLocation location;
    static_assert(noexcept(mapper.ceil(0, value)), "no event exceptions");
    static_assert(noexcept(mapper.locate(0, 0, location)), "no location exceptions");
    check(!mapper.valid(), "default invalid");
    failure(mapper, 0, 0, true, true);
    for (const auto rates : {std::array<std::uint32_t, 2>{0, 1}, {1, 0}, {0, 0}}) {
        check(mapper.configure(1, 1), "valid before invalid configure");
        check(!mapper.configure(rates[0], rates[1]) && !mapper.valid(), "invalid configure invalidates");
        failure(mapper, umax, umax, true, true);
    }
    check(mapper.configure(1, 1), "identity configure");
    check(mapper.ceil(umax, value) && value == umax, "full unsigned event endpoint");
    check(mapper.locate(std::uint64_t(imax), 0, location) && location.frame == imax,
          "positive signed endpoint");
    check(mapper.locate(0, std::uint64_t(imax) + 1, location) && location.frame == imin &&
          location.fraction == 0, "exact negative signed endpoint");
    check(mapper.locate(umax, umax, location) && location.frame == 0 && location.fraction == 0,
          "large offsets subtract before scaling");
    failure(mapper, std::uint64_t(imax) + 1, 0, false, true);
    failure(mapper, 0, std::uint64_t(imax) + 2, false, true);
    check(mapper.configure(5, 7), "overflow fixture configure");
    failure(mapper, UINT64_C(13176245766935394011), 0, true, true); // floor=UINT64_MAX, fraction=2/5
    check(mapper.configure(1, std::numeric_limits<std::uint32_t>::max()), "max target rate");
    failure(mapper, umax, 0, true, true);
    check(mapper.configure(std::numeric_limits<std::uint32_t>::max(),
                           std::numeric_limits<std::uint32_t>::max()), "both max rates");
    check(mapper.ceil(umax, value) && value == umax, "max rate reduction identity");
    check(mapper.configure(44100, 48000) && mapper.locate(0, 120, location), "preroll configure");
    check(location.frame == -131 && location.fraction == 57. / 147., "negative 160/147 preroll");
    check(mapper.ceil(147, value) && value == 160, "exact integer coincidence");
    const auto copy = mapper;
    check(copy.locate(0, 120, location) && location.frame == -131, "copy retains configuration");
    const auto before = allocations;
    // Exhaust all 1..31 rate pairs, both signs of the offset, zero, fractional
    // boundaries and endpoint coincidences, with no mapper heap allocation.
    for (std::uint32_t source = 1; source <= 31; ++source)
        for (std::uint32_t target = 1; target <= 31; ++target)
            for (std::uint64_t frame = 0; frame < 150; ++frame) {
                smallOracle(source, target, frame, 0);
                smallOracle(source, target, frame, 120);
            }
    check(allocations == before, "configure/ceil/locate allocate no memory");
}

// Line protocol for the Python arbitrary-precision oracle. Parsing and output
// are test infrastructure only, not part of the runtime API or its state.
int oracleDriver() {
    std::uint32_t source = 0, target = 0;
    std::uint64_t frame = 0, offset = 0;
    while (std::cin >> source >> target >> frame >> offset) {
        IntegerRateFrameMapper mapper;
        const bool configured = mapper.configure(source, target);
        std::uint64_t ceiling = 917;
        FrameLocation location{113, .25};
        const bool ceiled = mapper.ceil(frame, ceiling);
        const bool located = mapper.locate(frame, offset, location);
        std::cout << configured << ' ' << ceiled << ' ' << ceiling << ' ' << located << ' '
                  << location.frame << ' ' << std::hexfloat << location.fraction << '\n';
    }
    return std::cin.eof() ? 0 : 1;
}
} // namespace

void* operator new(std::size_t size) {
    ++allocations;
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--oracle") return oracleDriver();
    contracts();
    std::printf("integer frame clock contracts passed: %llu cases\n",
                static_cast<unsigned long long>(cases));
}
