// SPDX-License-Identifier: MIT
// Inspection only: retain named native assembly boundaries, never time these.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include <dsp_lab/runtime_period_hints.hpp>
#undef private

using namespace dsp_lab::runtime;
extern "C" {
[[gnu::noinline]] void crossing_literal_verify(
    const CrossingPeriodHints* hints, CrossingPeriodCandidate* candidate) noexcept {
    hints->verify(*candidate);
}
[[gnu::noinline]] void crossing_cached_verify(
    const CrossingPeriodHints* hints, CrossingPeriodCandidate* candidate,
    CrossingVerificationPair* pairs, std::size_t capacity) noexcept {
    hints->verifyCached(*candidate, {pairs, capacity});
}
[[gnu::noinline]] const CrossingPeriodResult* crossing_default_push(
    CrossingPeriodHints* hints, double sample) noexcept {
    return &hints->push(sample);
}
[[gnu::noinline]] const CrossingPeriodResult* crossing_scratch_push(
    CrossingPeriodHints* hints, double sample,
    CrossingVerificationPair* pairs, std::size_t capacity) noexcept {
    return &hints->pushWithVerificationScratch(sample, {pairs, capacity});
}
}
