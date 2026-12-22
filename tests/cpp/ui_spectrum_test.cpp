// SPDX-License-Identifier: MIT
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <dsp_lab/ui_spectrum.hpp>
#include <limits>
#include <new>

namespace {
bool trackAllocations = false;
std::size_t allocationCount = 0;
using namespace dsp_lab::ui;

void check(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
bool close(double a, double b) { return std::abs(a - b) < 1e-14; }

void knownKernels() {
    const std::array<double, 5> source{{0., 0., 1., 0., 0.}};
    const std::array<double, 5> weights{{1., 4., 6., 4., 1.}};
    const std::array<double, 5> expected{{.0625, .25, .375, .25, .0625}};
    std::array<double, 5> output{};
    check(smoothSpectrumNeighbors(source.data(), source.size(), weights.data(), 2,
                                  output.data(), SpectrumBoundary::Clamp), "binomial impulse valid");
    check(output == expected, "five-tap impulse equals hand-calculated kernel");
    const auto original = source;
    const std::array<double, 5> normalized{{.0625, .25, .375, .25, .0625}};
    std::array<double, 5> scaled{};
    check(smoothSpectrumNeighbors(source.data(), source.size(), normalized.data(), 2,
                                  scaled.data(), SpectrumBoundary::Clamp) && scaled == output,
          "positive kernel scaling does not change this exactly representable result");
    check(source == original, "source is read-only");
    const std::array<double, 5> edge{{1., 0., 0., 0., 0.}};
    check(smoothSpectrumNeighbors(edge.data(), edge.size(), weights.data(), 2,
                                  output.data(), SpectrumBoundary::Clamp), "clamped edge valid");
    check(output[0] == .6875 && output[1] == .3125 && output[2] == .0625,
          "clamp repeats endpoints under the full kernel");
    check(smoothSpectrumNeighbors(edge.data(), edge.size(), weights.data(), 2,
                                  output.data(), SpectrumBoundary::Renormalize), "truncated edge valid");
    check(close(output[0], 6. / 11.) && close(output[1], 4. / 15.) && output[2] == .0625,
          "truncation renormalizes only available weights");
    const std::array<double, 3> causal{{1., 0., 0.}};
    const std::array<double, 3> ramp{{1., 2., 3.}};
    std::array<double, 3> shifted{};
    check(smoothSpectrumNeighbors(ramp.data(), ramp.size(), causal.data(), 1,
                                  shifted.data(), SpectrumBoundary::Clamp), "asymmetric kernel accepted");
    check(shifted == std::array<double, 3>{{1., 1., 2.}}, "tap ordering is left-to-right");
    for (auto boundary : {SpectrumBoundary::Clamp, SpectrumBoundary::Renormalize}) {
        std::array<double, 9> constant{}, filtered{};constant.fill(6.30957344480193e-8);
        check(smoothSpectrumNeighbors(constant.data(), constant.size(), weights.data(), 2,
                                      filtered.data(), boundary) && filtered == constant,
              "constant power/floor is reproduced exactly, including edges");
        const double one = .75;double result = -1.;
        check(smoothSpectrumNeighbors(&one, 1, weights.data(), 2, &result, boundary) && result == one,
              "single point with radius beyond sequence remains constant");
    }
}

void validationAndAliasing() {
    std::array<double, 3> source{{1., 2., 3.}}, weights{{1., 2., 1.}}, output{{-9., -8., -7.}};
    const auto untouched = output;
    const auto reject = [&](const double* s, std::size_t n, const double* w, std::size_t r,
                            SpectrumBoundary b = SpectrumBoundary::Clamp) {
        check(!smoothSpectrumNeighbors(s, n, w, r, output.data(), b) && output == untouched,
              "invalid request leaves destination unchanged");
    };
    reject(nullptr, 3, weights.data(), 1);
    reject(source.data(), 3, nullptr, 1);
    check(!smoothSpectrumNeighbors(source.data(), 3, weights.data(), 1, nullptr,
                                   SpectrumBoundary::Clamp), "null output rejected");
    reject(source.data(), std::numeric_limits<std::size_t>::max(), weights.data(), 1);
    reject(source.data(), 3, weights.data(), std::numeric_limits<std::size_t>::max());
    reject(source.data(), 3, weights.data(), 1, static_cast<SpectrumBoundary>(999));
    check(smoothSpectrumNeighbors(nullptr, 0, nullptr, std::numeric_limits<std::size_t>::max(),
                                  nullptr, static_cast<SpectrumBoundary>(999)), "empty sequence is a no-op");
    for (double bad : {std::numeric_limits<double>::quiet_NaN(),
                      std::numeric_limits<double>::infinity(),
                      -std::numeric_limits<double>::infinity()}) {
        source[2] = bad;reject(source.data(), 3, weights.data(), 1);source[2] = 3.;
        weights[2] = bad;reject(source.data(), 3, weights.data(), 1);weights[2] = 1.;
    }
    weights[2] = -1.;reject(source.data(), 3, weights.data(), 1);weights[2] = 1.;
    const std::array<double, 3> zero{{0., 0., 0.}};
    reject(source.data(), 3, zero.data(), 1);
    const double huge = std::numeric_limits<double>::max();
    const std::array<double, 3> overflow{{huge, huge, huge}};
    reject(source.data(), 3, overflow.data(), 1);
    const std::array<double, 3> noLastSupport{{0., 0., 1.}};
    reject(source.data(), 3, noLastSupport.data(), 1, SpectrumBoundary::Renormalize);
    std::array<double, 8> memory{{1., 2., 3., -1., -2., -3., -4., -5.}};
    const auto original = memory;
    check(!smoothSpectrumNeighbors(memory.data(), 3, weights.data(), 1, memory.data(),
                                   SpectrumBoundary::Clamp) && memory == original,
          "exact input/output alias rejected");
    check(!smoothSpectrumNeighbors(memory.data(), 3, weights.data(), 1, memory.data() + 1,
                                   SpectrumBoundary::Clamp) && memory == original,
          "partial input/output alias rejected");
    check(!smoothSpectrumNeighbors(source.data(), 3, memory.data(), 1, memory.data() + 2,
                                   SpectrumBoundary::Clamp) && memory == original,
          "kernel/output overlap rejected before weights can change");
    const double identity = 2.;
    check(smoothSpectrumNeighbors(memory.data(), 3, &identity, 0, memory.data() + 3,
                                  SpectrumBoundary::Clamp), "adjacent nonoverlapping spans accepted");
    check(memory[3] == 1. && memory[4] == 2. && memory[5] == 3., "radius-zero identity is exact");
    std::array<double, 3> readOnlyBoth{{1., 2., 1.}}, result{};
    check(smoothSpectrumNeighbors(readOnlyBoth.data(), 3, readOnlyBoth.data(), 1,
                                  result.data(), SpectrumBoundary::Clamp) &&
          result == std::array<double, 3>{{1.25, 1.5, 1.25}},
          "read-only source and kernel may share storage");
}

void finiteBounds() {
    const double huge = std::numeric_limits<double>::max();
    const std::array<double, 3> weights{{1., 1., 1.}};
    const std::array<double, 2> opposite{{huge, -huge}};
    std::array<double, 2> result{};
    check(smoothSpectrumNeighbors(opposite.data(), opposite.size(), weights.data(), 1,
                                  result.data(), SpectrumBoundary::Clamp), "extreme signed finite values accepted");
    check(std::isfinite(result[0]) && std::isfinite(result[1]) &&
          close(result[0] / huge, 1. / 3.) && close(result[1] / huge, -1. / 3.),
          "scaled accumulation avoids overflowing weighted products");
    const std::array<double, 2> constant{{huge, huge}};
    check(smoothSpectrumNeighbors(constant.data(), constant.size(), weights.data(), 1,
                                  result.data(), SpectrumBoundary::Clamp) && result == constant,
          "maximum finite constant is reproduced exactly");
    std::array<double, 33> source{}, output{};
    for (std::size_t i = 0; i < source.size(); ++i)source[i] = std::sin(double(i) * .7);
    const std::array<double, 5> kernel{{1., 4., 6., 4., 1.}};
    for (auto boundary : {SpectrumBoundary::Clamp, SpectrumBoundary::Renormalize}) {
        check(smoothSpectrumNeighbors(source.data(), source.size(), kernel.data(), 2,
                                      output.data(), boundary), "bounded finite sequence accepted");
        for (double value : output)check(std::isfinite(value) && value >= -1. && value <= 1.,
                                         "nonnegative weights keep output inside source range");
    }
}

void allocations() {
    trackAllocations = true;void* probe = ::operator new(8);trackAllocations = false;
    ::operator delete(probe);check(allocationCount == 1, "allocation probe observes an allocation");
    allocationCount = 0;
    std::array<double, 9> source{}, output{};
    const std::array<double, 5> weights{{1., 4., 6., 4., 1.}};
    volatile double used = 0.;
    trackAllocations = true;
    for (int i = 0; i < 10000; ++i) {
        source[4] = double(i % 101) / 100.;
        const auto boundary = i & 1 ? SpectrumBoundary::Clamp : SpectrumBoundary::Renormalize;
        check(smoothSpectrumNeighbors(source.data(), source.size(), weights.data(), 2,
                                      output.data(), boundary), "allocation probe inputs valid");
        used = used + output[4];
    }
    trackAllocations = false;
    check(used > 0. && allocationCount == 0, "spatial smoothing allocates no memory");
}
} // namespace

#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_TEST_NOINLINE __attribute__((noinline))
#else
#define DSP_LAB_TEST_NOINLINE
#endif
DSP_LAB_TEST_NOINLINE void* operator new(std::size_t n) {
    if (trackAllocations)++allocationCount;
    if (void* p = std::malloc(n ? n : 1))return p;
    throw std::bad_alloc();
}
DSP_LAB_TEST_NOINLINE void operator delete(void* p) noexcept { std::free(p); }
DSP_LAB_TEST_NOINLINE void* operator new[](std::size_t n) { return ::operator new(n); }
DSP_LAB_TEST_NOINLINE void operator delete[](void* p) noexcept { ::operator delete(p); }
DSP_LAB_TEST_NOINLINE void operator delete(void* p, std::size_t) noexcept { std::free(p); }
DSP_LAB_TEST_NOINLINE void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

int main() {
    knownKernels();validationAndAliasing();finiteBounds();allocations();
    std::puts("spatial spectrum neighbor contracts passed");
}
