// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_blocks.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace {
bool track = false;
std::size_t allocations = 0;
void check(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
template<class T> bool equal(const T& a, const T& b) { return std::memcmp(&a, &b, sizeof(T)) == 0; }
using namespace dsp_lab::runtime;
constexpr std::size_t count = 8192;
using Audio = std::array<double, count>;
Audio input() {
    Audio result{};
    std::uint32_t state = 17;
    for (std::size_t i = 0; i < count; ++i) {
        state = state * 1664525u + 1013904223u;
        result[i] = .2 * std::sin(double(i) * .37) + double(state & 65535u) * 1e-6;
        if (i % 37 == 0) result[i] = -0.;
        if (i % 41 == 0) result[i] = std::numeric_limits<double>::denorm_min();
        if (i >= 7168) result[i] = 0.;
    }
    return result;
}

template<BlockBackend Backend, TransposedArithmetic Arithmetic>
Audio render(const Audio& source, std::size_t callback, bool inPlace,
             std::array<double,6>* finalState = nullptr) {
    BiquadCascadeF64<3, Backend, Arithmetic> filter;
    Audio result = source;
    const std::array<std::size_t, 8> irregular{1, 37, 2, 511, 3, 128, 4, 29};
    std::size_t offset = 0, calls = 0;
    track = true;
    while (offset < count) {
        if (offset % 2048 == 0) {
            for (std::size_t stage = 0; stage < 3; ++stage)
                check(filter.setCoefficients(stage, offset % 4096 == 0
                    ? std::array<double,5>{.25, .5, .25, -.3, .2}
                    : std::array<double,5>{.3, -.1, .15, -.2, .1}), "set coefficient at exact event");
            if (offset == 4096) filter.reset();
            if (offset == 6144) {
                auto saved = filter.state();
                filter.reset();
                filter.restoreState(saved);
                check(equal(saved, filter.state()), "restore retains every state bit");
            }
        }
        const std::size_t n = std::min({callback ? callback : irregular[calls % irregular.size()],
                                        count - offset, 2048 - offset % 2048});
        check(filter.process((inPlace ? result.data() : source.data()) + offset,
                             result.data() + offset, n), "process accepted block");
        offset += n;
        ++calls;
    }
    track = false;
    if (finalState) *finalState = filter.state();
    check(filter.latencySamples() == 0, "no buffering latency");
    return result;
}

void portableReference() {
    const auto source = input();
    Audio expected{};
    BiquadCascadeF64<1> filter;
    check(filter.setCoefficients(0, {.25,.5,.25,-.3,.2}), "set portable coefficients");
    double z1 = 0., z2 = 0.;
    for (std::size_t i = 0; i < count; ++i)
        expected[i] = biquadTransposed(source[i], .25,.5,.25,-.3,.2,z1,z2);
    Audio actual{};
    check(filter.process(source.data(), actual.data(), count), "portable reference process");
    check(equal(expected, actual), "portable default matches existing sample helper byte for byte");
    check(equal(filter.state(), std::array<double,2>{z1,z2}), "portable reference final state exact");
}

template<BlockBackend Backend, TransposedArithmetic Arithmetic> void filters() {
    const auto source = input();
    std::array<double,6> expectedState{};
    const auto expected = render<BlockBackend::portable, Arithmetic>(source, 1, false, &expectedState);
    for (std::size_t block : {std::size_t(0),std::size_t(1),std::size_t(2),std::size_t(3),
                              std::size_t(4),std::size_t(37),std::size_t(128),std::size_t(511)}) {
        for (bool inPlace : {false, true}) {
            std::fprintf(stderr, "block-contract: backend=%d arithmetic=%d block=%zu inplace=%d\n",
                int(Backend), int(Arithmetic), block, int(inPlace));
            std::array<double,6> actualState{};
            const auto actual = render<Backend, Arithmetic>(source, block, inPlace, &actualState);
            check(equal(expected, actual), "exact callback/in-place/automation/reset agreement");
            check(equal(expectedState, actualState), "exact final state across callbacks and backends");
        }
    }
    BiquadCascadeF64<3, Backend, Arithmetic> filter;
    std::fputs("block-contract: invalid arguments\n", stderr);
    Audio result{};
    result.fill(.75);
    const auto before = result;
    const auto saved = filter.state();
    check(filter.process(nullptr, nullptr, 0), "zero frames accepts null pointers");
    check(!filter.process(nullptr, result.data(), 4), "reject null input");
    check(!filter.process(source.data(), nullptr, 4), "reject null output");
    check(!filter.setCoefficients(3, {1.,0.,0.,0.,0.}), "reject invalid stage");
    if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t))
        check(!filter.process(source.data(), result.data(),
              std::size_t(std::numeric_limits<std::uint32_t>::max()) + 1), "reject count overflow");
    check(equal(saved, filter.state()) && equal(before, result), "invalid calls preserve state and output");
    std::fputs("block-contract: maximum stage count\n", stderr);
    // Both stage-count endpoints are valid without heap allocation.
    BiquadCascadeF64<255, Backend, Arithmetic> maximum;
    double impulse[4] = {1.,0.,0.,0.};
    check(maximum.process(impulse,impulse,4), "255 unity sections process");
    check(impulse[0] == 1. && impulse[1] == 0. && impulse[2] == 0. && impulse[3] == 0.,
          "255 unity sections preserve the complete impulse");
    double expectedGain = 1.;
    for (std::size_t stage=0; stage<255; ++stage) {
        check(maximum.setCoefficients(stage, {.999,0.,0.,0.,0.}), "set every maximum-size section");
        expectedGain *= .999;
    }
    maximum.reset();
    impulse[0] = 1.;
    check(maximum.process(impulse,impulse,4), "process all 255 updated sections");
    check(impulse[0] == expectedGain && impulse[1] == 0. && impulse[2] == 0. && impulse[3] == 0.,
          "all maximum-size coefficient updates match the scalar gain chain");
    std::fputs("block-contract: maximum stage count passed\n", stderr);
}

template<BlockBackend Backend> void multiply() {
    std::array<float,1024> first{}, second{}, expected{}, result{};
    for (std::size_t i = 0; i < first.size(); ++i) {
        first[i] = float(std::sin(i * .17));
        second[i] = float(std::cos(i * .31));
        if (i % 17 == 0) first[i] = -0.f;
        if (i % 19 == 0) first[i] = std::numeric_limits<float>::denorm_min();
        expected[i] = first[i] * second[i];
    }
    for (std::size_t n : {std::size_t(0),std::size_t(1),std::size_t(2),std::size_t(3),
                         std::size_t(4),std::size_t(37),std::size_t(128),std::size_t(511),first.size()}) {
        result.fill(.123f);
        track = true;
        check(multiplyF32<Backend>(first.data(),second.data(),result.data(),n), "multiply accepted count");
        track = false;
        check(std::memcmp(expected.data(),result.data(),n*sizeof(float)) == 0, "multiply exact");
        for (std::size_t i = n; i < result.size(); ++i) check(result[i] == .123f, "multiply bounds");
        result = first;
        check(multiplyF32<Backend>(result.data(),second.data(),result.data(),n), "multiply alias first");
        check(std::memcmp(expected.data(),result.data(),n*sizeof(float)) == 0, "first alias exact");
        result = second;
        check(multiplyF32<Backend>(first.data(),result.data(),result.data(),n), "multiply alias second");
        check(std::memcmp(expected.data(),result.data(),n*sizeof(float)) == 0, "second alias exact");
        result = first;
        check(multiplyF32<Backend>(result.data(),result.data(),result.data(),n), "multiply aliases both");
        for (std::size_t i=0; i<n; ++i) {
            const float square = first[i] * first[i];
            check(equal(square,result[i]), "both aliases exact");
        }
    }
    check(multiplyF32<Backend>(nullptr,nullptr,nullptr,0), "empty multiply");
    result.fill(.5f);
    const auto saved = result;
    check(!multiplyF32<Backend>(nullptr,second.data(),result.data(),4), "reject invalid multiply");
    check(equal(saved,result), "invalid multiply leaves output unchanged");
}
}

void* operator new(std::size_t size) {
    if (track) ++allocations;
    if (void* p=std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
void operator delete[](void* p,std::size_t) noexcept { std::free(p); }

int main() {
    std::fputs("block-contract: portable reference\n", stderr);
    portableReference();
    std::fputs("block-contract: separate filters\n", stderr);
    filters<BlockBackend::portable, TransposedArithmetic::separate>();
    std::fputs("block-contract: fused filters\n", stderr);
    filters<BlockBackend::portable, TransposedArithmetic::fused>();
    std::fputs("block-contract: multiplication\n", stderr);
    multiply<BlockBackend::portable>();
#if defined(DSP_LAB_HAS_CMSIS_NEON) && DSP_LAB_HAS_CMSIS_NEON
    filters<BlockBackend::cmsisNeon, TransposedArithmetic::fused>();
    multiply<BlockBackend::cmsisNeon>();
#endif
    check(allocations == 0, "no processing allocations");
    std::puts("block kernels: exact callbacks, automation, reset, in-place, bounds and allocation contracts pass");
}
