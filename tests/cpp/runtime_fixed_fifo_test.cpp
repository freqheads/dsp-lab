// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_fixed_fifo.hpp>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <limits>
#include <new>
#include <type_traits>

static bool forbidAllocation = false;
void* operator new(std::size_t n) {
    if (forbidAllocation) std::abort();
    if (auto* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }

using Frame = std::array<std::int32_t, 2>;
template<std::size_t N>
void verify() {
    using Queue = dsp_lab::runtime::FixedFifo<Frame, N>;
    static_assert(std::is_trivially_copyable_v<Queue>);
    Queue q;
    std::deque<Frame> oracle;
    std::uint32_t rng = 0x3b179a25;
    auto random = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    for (unsigned i = 0; i < 200000; ++i) {
        const auto action = random() % 8;
        Frame output{1234, -5678};
        const Frame sentinel = output;
        const Frame payload{static_cast<std::int32_t>(random() & 0xffffff),
                            -static_cast<std::int32_t>(random() & 0xffffff)};
        if (action < 4) {
            const bool accepted = oracle.size() < N;
            forbidAllocation = true;
            const bool ok = q.push(payload);
            forbidAllocation = false;
            assert(ok == accepted);
            if (accepted) oracle.push_back(payload);
        } else if (action < 6) {
            forbidAllocation = true;
            const bool ok = q.pop(output);
            forbidAllocation = false;
            assert(ok == !oracle.empty());
            if (ok) { assert(output == oracle.front()); oracle.pop_front(); }
            else assert(output == sentinel);
        } else if (action == 6) {
            forbidAllocation = true;
            const bool ok = q.peek(output);
            forbidAllocation = false;
            assert(ok == !oracle.empty());
            assert(output == (ok ? oracle.front() : sentinel));
        } else if (i % 199 == 0) { q.clear(); oracle.clear(); }
        assert(q.size() == oracle.size());
        assert(q.empty() == oracle.empty());
        assert(q.full() == (oracle.size() == N));
        if (i % 997 == 0) {
            forbidAllocation = true;
            auto copy = q;
            auto assigned = Queue{};
            assigned = copy;
            for (const auto& item : oracle) {
                assert(copy.pop(output) && output == item);
                assert(assigned.pop(output) && output == item);
            }
            assert(copy.empty() && assigned.empty());
            assert(q.size() == oracle.size());
            forbidAllocation = false;
        }
    }
    std::array<Frame, N> actual{};
    for (std::size_t i = 0; i < N; ++i) actual[i] = {static_cast<std::int32_t>(i), -7};
    forbidAllocation = true;
    assert(q.prepare(actual.data(), N) && q.full());
    // Repeated wrap at every capacity, including the non-power-of-two case.
    for (std::size_t i = 0; i < 3 * N + 17; ++i) {
        Frame wrapped{};
        assert(q.pop(wrapped) && wrapped == (Frame{static_cast<std::int32_t>(i), -7}));
        assert(q.push(Frame{static_cast<std::int32_t>(i + N), -7}) && q.full());
        if (i % N == 0) {
            auto snapshot = q;
            assert(snapshot.pop(wrapped) && wrapped == (Frame{static_cast<std::int32_t>(i + 1), -7}));
            assert(q.full());
        }
    }
    assert(q.prepare(actual.data(), N) && q.full());
    assert(!q.prepare(nullptr, 1));
    assert(!q.prepare(actual.data(), std::numeric_limits<std::size_t>::max()));
    assert(!q.push(Frame{111, 222}));
    for (const auto& item : actual) { Frame out{}; assert(q.pop(out) && out == item); }
    Frame out{3, 4};
    assert(!q.pop(out) && out == (Frame{3, 4}));
    assert(!q.peek(out) && out == (Frame{3, 4}));
    assert(q.prepare(nullptr, 0) && q.empty());
    assert(q.push(Frame{-8388608, 8388607}));
    q.clear();
    assert(q.empty() && q.push(Frame{8, 9}) && q.pop(out) && out == (Frame{8, 9}));
    forbidAllocation = false;
}

template<std::size_t N>
void verifyReplaceFront() {
    using Queue = dsp_lab::runtime::FixedFifo<Frame, N>;
    Queue q;
    const Frame emptySentinel{7, -9};
    forbidAllocation = true;
    assert(!q.replaceFront(emptySentinel) && q.empty() && q.size() == 0);
    Frame untouched{123, 456};
    assert(!q.peek(untouched) && untouched == (Frame{123, 456}));
    forbidAllocation = false;
    std::deque<Frame> oracle;
    for (std::size_t i = 0; i < N; ++i) {
        const Frame value{static_cast<std::int32_t>(i), 17};
        forbidAllocation = true;
        assert(q.push(value));
        forbidAllocation = false;
        oracle.push_back(value);
    }
    // Retain full occupancy while wrapping both cursors, replacing only the
    // actual oldest item. Non-power-of-two capacity3 is intentional.
    for (std::size_t i = 0; i < 3 * N + 17; ++i) {
        const Frame replacement{-static_cast<std::int32_t>(i) - 1, 99};
        forbidAllocation = true;
        assert(q.replaceFront(replacement) && q.full() && q.size() == N);
        Frame front{};
        assert(q.peek(front) && front == replacement);
        if (i % 997 == 0) {
            auto copy = q;
            const Frame independent{555, -777};
            assert(copy.replaceFront(independent) && copy.size() == N);
            assert(copy.pop(front) && front == independent);
            assert(q.peek(front) && front == replacement && q.full());
            // Check every other queued cell stayed unchanged in the copy.
            for (std::size_t j = 1; j < N; ++j)
                assert(copy.pop(front) && front == oracle[j]);
            assert(copy.empty());
        }
        forbidAllocation = false;
        oracle.front() = replacement;
        forbidAllocation = true;
        Frame popped{};
        assert(q.pop(popped) && popped == replacement);
        const Frame appended{static_cast<std::int32_t>(N + i), -17};
        assert(q.push(appended) && q.full());
        forbidAllocation = false;
        oracle.pop_front();
        oracle.push_back(appended);
    }
    forbidAllocation = true;
    for (const auto& expected : oracle) {
        Frame actual{};
        assert(q.pop(actual) && actual == expected);
    }
    assert(q.empty() && !q.replaceFront(Frame{1, 2}));
    forbidAllocation = false;
}

int main() {
    verify<1>(); verify<3>(); verify<8192>();
    verifyReplaceFront<1>(); verifyReplaceFront<3>(); verifyReplaceFront<8192>();
    std::cout << "PASS fixed FIFO independent oracle, wrap, copy, prepare, replace-front-only, full/empty, noalloc\n";
}
