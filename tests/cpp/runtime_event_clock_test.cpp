// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_event_clock.hpp>
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <vector>

namespace {
std::size_t allocations = 0;
bool track = false;
using Clock = dsp_lab::runtime::FixedEventClock<unsigned, 16>;
}
void* operator new(std::size_t count) {
    if (track) ++allocations;
    if (auto* p = std::malloc(count ? count : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

int main() {
    Clock clock;
    const auto yes = [](const Clock::Event&, Clock&) noexcept { return true; };
    assert(!clock.valid() && !clock.now() && !clock.next());
    assert(!clock.scheduleAt(0, 0) && !clock.scheduleAfter(0, 0));
    assert(!clock.advanceTo(0, 1, yes));
    assert(clock.reset(100) && clock.now() == 100);
    assert(!clock.scheduleAt(99, 0));
    assert(clock.scheduleAt(110, 1) && clock.scheduleAt(105, 2));
    assert(clock.scheduleAt(105, 3) && clock.scheduleAt(105, 4));
    std::array<unsigned, 5> delivered{};
    std::size_t count = 0;
    track = true;
    assert(clock.advanceTo(110, 5, [&](const Clock::Event& e, Clock& pending) noexcept {
        assert(pending.now() == e.at);
        assert(!pending.reset(0) && !pending.advanceTo(e.at, 1, yes));
        delivered[count++] = e.token;
        if (e.token == 2) assert(pending.scheduleAfter(0, 5));
        return true;
    }));
    track = false;
    assert(!allocations && count == 5);
    assert((delivered == std::array<unsigned, 5>{{2, 3, 4, 5, 1}}));
    assert(clock.now() == 110 && !clock.size());
    assert(clock.scheduleAt(120, 1));
    assert(!clock.advanceTo(120, 0, yes) && clock.now() == 110 && clock.size() == 1);
    assert(!clock.advanceTo(120, 1, [](const auto&, auto&) noexcept { return false; }));
    assert(clock.now() == 110 && clock.next()->token == 1);
    assert(!clock.advanceTo(120, 3, [](const auto& event, auto& pending) noexcept {
        return pending.scheduleAt(event.at, event.token);
    }));
    assert(clock.now() == 110 && clock.size() == 1); // budget rolls back recursion
    auto copy = clock;
    assert(copy.cancel(1) == 1 && clock.size() == 1);
    assert(copy.advanceTo(120, 0, yes) && copy.now() == 120);
    assert(clock.reset(std::numeric_limits<std::uint64_t>::max()));
    assert(!clock.scheduleAfter(1, 1) && !clock.advanceBy(1, 1, yes));
    assert(clock.scheduleAfter(0, 1) && clock.advanceBy(0, 1, yes));
    assert(!clock.advanceTo(0, 1, yes));
    assert(clock.reset(0));
    for (unsigned i = 0; i < 16; ++i) assert(clock.scheduleAt(10, i));
    assert(!clock.scheduleAt(10, 17) && clock.cancel(3) == 1);
    assert(clock.scheduleAt(10, 17));

    struct Reference { std::uint64_t at, order; unsigned token; };
    std::vector<Reference> reference;
    std::uint64_t now = 0, order = 0, random = 0x123456789abcdefULL;
    const auto draw = [&]() { random ^= random << 13; random ^= random >> 7; random ^= random << 17; return random; };
    assert(clock.reset(0));
    for (unsigned test = 0; test < 30000; ++test) {
        const auto op = draw() % 4; const auto token = unsigned(draw() % 23);
        if (op < 2) {
            const auto at = now + draw() % 21;
            const bool expected = reference.size() != 16;
            assert(clock.scheduleAt(at, token) == expected);
            if (expected) reference.push_back({at, order++, token});
        } else if (op == 2) {
            const auto before = reference.size();
            reference.erase(std::remove_if(reference.begin(), reference.end(), [&](const auto& e) { return e.token == token; }), reference.end());
            assert(clock.cancel(token) == before - reference.size());
        } else {
            const auto target = now + draw() % 17;
            auto pending = reference;
            std::stable_sort(pending.begin(), pending.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
            std::vector<unsigned> expected, actual;
            for (const auto& e : pending) if (e.at <= target) expected.push_back(e.token);
            const bool reject = test % 7 == 0 && !expected.empty();
            assert(clock.advanceTo(target, 16, [&](const auto& e, auto& staged) noexcept {
                assert(staged.now() == e.at);actual.push_back(e.token);return !reject;
            }) == !reject);
            if (!reject) {
                assert(actual == expected);
                reference.erase(std::remove_if(reference.begin(), reference.end(), [&](const auto& e) { return e.at <= target; }), reference.end());
                now = target;
            }
        }
        assert(clock.now() == now && clock.size() == reference.size());
        if (reference.empty()) assert(!clock.next());
        else {
            const auto first = std::min_element(reference.begin(), reference.end(), [](const auto& a, const auto& b) { return a.at < b.at || (a.at == b.at && a.order < b.order); });
            assert(clock.next()->at == first->at && clock.next()->token == first->token);
        }
    }
    std::cout << "PASS fixed event clock:30000 independent-model operations, ties, recursive scheduling, bounds, rollback, copies and zero allocations\n";
}
