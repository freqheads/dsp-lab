// SPDX-License-Identifier: MIT
// Frozen-reference preservation fixture. Emits every scalar observation, never audio.
// Compile this same source twice against baseline/candidate include precedence.
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include "allocation_test_attributes.hpp"
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>

namespace {
bool trackAllocations = false;
std::uint64_t allocations = 0, frees = 0, checks = 0, successfulPushes = 0, successfulReads = 0;
std::uint64_t hash = UINT64_C(1469598103934665603);
std::array<std::uint64_t, 262144> observations{};
std::size_t observationCount = 0;
void mix(std::uint64_t value) noexcept {
    if (observationCount == observations.size()) std::abort();
#if defined(DSP_LAB_TEST_CORRUPT_OBSERVATION)
    if (observationCount == 17) value ^= UINT64_C(1);
#endif
    observations[observationCount++] = value;
    for (unsigned byte = 0; byte < 8; ++byte) {
        hash ^= (value >> (byte * 8)) & 255;
        hash *= UINT64_C(1099511628211);
    }
}
void expect(bool value) noexcept { ++checks; if (!value) std::abort(); }
void mixDouble(double value) noexcept {
    std::uint64_t bits = 0; std::memcpy(&bits, &value, sizeof bits); mix(bits);
}
float floatBits(std::uint32_t bits) noexcept {
    float value = 0; std::memcpy(&value, &bits, sizeof bits); return value;
}
std::uint64_t fpcr() noexcept {
#if defined(__aarch64__)
    std::uint64_t value; __asm__ volatile("mrs %0, fpcr" : "=r"(value)); return value;
#else
    return 0;
#endif
}
void setFpcr(std::uint64_t value) noexcept {
#if defined(__aarch64__)
    __asm__ volatile("msr fpcr, %0\nisb" :: "r"(value) : "memory");
#else
    (void)value;
#endif
}
float sample(std::size_t i, std::size_t channel) noexcept {
    // Exactly representable dyadic numeric data, including both zero signs.
    if (i % 19 == 0) return channel ? -0.f : 0.f;
    const int numerator = int((i * 37 + channel * 71) % 1021) - 510;
    return float(numerator) * 0x1p-10f;
}

template<class Cache>
void rejectedRead(Cache& cache, const typename Cache::Histories& owners, double age) {
    typename Cache::Values output; output.fill(-321.25);
    const auto before = output;
    expect(std::feclearexcept(FE_ALL_EXCEPT) == 0);
    expect(!cache.tryRead(owners, age, output));
    mix(unsigned(std::fetestexcept(FE_ALL_EXCEPT)));
    expect(std::memcmp(output.data(), before.data(), sizeof(output)) == 0);
}

template<class Cache, std::size_t Channels, bool FloatBasis = false>
void exercise(const char* label, std::size_t capacity, bool differentSeams) {
    using History = typename Cache::History;
    std::array<History, Channels> history;
    typename Cache::Histories owners{};
    for (std::size_t c = 0; c < Channels; ++c) {
        expect(history[c].prepare(capacity, 8.f));
        if (differentSeams) for (std::size_t n = 0; n < c * 3; ++n) expect(history[c].write(sample(n, c)));
        owners[c] = &history[c];
    }
    dsp_lab::runtime::FloatStoredSincReader<double, 64, 1024> reader;
    reader.prepare(1., dsp_lab::runtime::SincPhaseInterpolation::linear);
    Cache cache;
    const bool prepared = cache.prepare(owners, 8.f, reader);
    expect(prepared); // The actual double/power-cache composition is mandatory.
    mix(capacity); mix(Channels); mix(differentSeams);
    for (const char* p = label; *p; ++p) mix(unsigned(*p));
    const auto callerFpcr = fpcr();
    const int callerRounding = std::fegetround();
    const std::array<int, 4> modes{{FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO}};
    for (int mode : modes) {
        expect(std::fesetround(mode) == 0);
        for (unsigned fz = 0; fz < 2; ++fz) {
            auto control = fpcr();
#if defined(__aarch64__)
            control = (control & ~(UINT64_C(1) << 24)) | (std::uint64_t(fz) << 24);
#endif
            setFpcr(control);
            for (auto& h : history) expect(h.reset());
            if (differentSeams)
                for (std::size_t c = 0; c < Channels; ++c)
                    for (std::size_t n = 0; n < c * 3; ++n) expect(history[c].write(sample(n, c)));
            expect(cache.reset(owners));
            mix(unsigned(mode)); mix(fz);
            // At least two complete ring turns expose every contiguous/seam case.
            for (std::size_t n = 0; n < capacity * 2 + 7; ++n) {
                const auto allocationStart = allocations, freeStart = frees;
                trackAllocations = true;
                for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(sample(n, c)));
                expect(std::feclearexcept(FE_ALL_EXCEPT) == 0);
                const bool pushed = cache.pushAfterWrite(owners);
                const int pushFlags = std::fetestexcept(FE_ALL_EXCEPT);
                mix(pushed); mix(unsigned(pushFlags));
                if (pushed) ++successfulPushes;
                typename Cache::Values output;
                output.fill(-123.25);
                const auto before = output;
                const double age = double(Cache::leftSupport + 1) + double(n % 4) * .25;
                expect(std::feclearexcept(FE_ALL_EXCEPT) == 0);
                const bool read = cache.tryRead(owners, age, output);
                const int readFlags = std::fetestexcept(FE_ALL_EXCEPT);
                mix(read); mix(unsigned(readFlags));
                if (read) ++successfulReads;
                else expect(std::memcmp(output.data(), before.data(), sizeof(output)) == 0);
                for (double value : output) mixDouble(value);
                const auto session = cache.beginReadSession(owners);
                mix(bool(session));
                if (session) {
                    typename Cache::Values tentative; tentative.fill(321.5);
                    expect(std::feclearexcept(FE_ALL_EXCEPT) == 0);
                    const bool staged = session.tryReadTentative(age, tentative);
                    mix(staged); mix(unsigned(std::fetestexcept(FE_ALL_EXCEPT)));
                    mix(session.validate());
                    for (double value : tentative) mixDouble(value);
                }
                trackAllocations = false;
                expect(allocations == allocationStart && frees == freeStart);
                expect(std::fegetround() == mode && fpcr() == control);
            }
            // Retained fallback/status semantics: unsafe samples, missing push,
            // raw-reset-only discontinuity and unchanged-owner rejection.
            for (std::uint32_t bits : {UINT32_C(1), UINT32_C(0x7f800000), UINT32_C(0x7fc00001), UINT32_C(0x41000001)}) {
                for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(c == 0 ? floatBits(bits) : 0.f));
                expect(std::feclearexcept(FE_ALL_EXCEPT) == 0);
                const bool pushed = cache.pushAfterWrite(owners);
                mix(pushed); mix(unsigned(std::fetestexcept(FE_ALL_EXCEPT)));
                expect(!pushed);
                for (auto& h : history) expect(h.reset());
                expect(cache.reset(owners));
            }
            if constexpr (FloatBasis) {
                // Raw owners certify these normal floats. The smaller value
                // exercises the unchanged cache input-magnitude rejection.
                for (float boundary : {0x1p-41f, 0x1p-40f, 0x1p-39f}) {
                    for (auto& h : history) expect(h.reset());
                    expect(cache.reset(owners));
                    for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(c == 0 ? boundary : 0.f));
                    expect(std::feclearexcept(FE_ALL_EXCEPT) == 0);
                    const bool pushed = cache.pushAfterWrite(owners);
                    mix(pushed); mix(unsigned(std::fetestexcept(FE_ALL_EXCEPT)));
                    expect(pushed == (boundary >= 0x1p-40f));
                }
            }
            for (auto& h : history) expect(h.reset());
            expect(cache.reset(owners));
            for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(.125f));
            expect(cache.pushAfterWrite(owners));
            const auto oldSession = cache.beginReadSession(owners);
            expect(bool(oldSession) && oldSession.validate());
            for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(-.25f));
            for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(.375f));
            mix(cache.pushAfterWrite(owners)); // Missing intermediate cache push.
            expect(!oldSession.validate());
            rejectedRead(cache, owners, double(Cache::leftSupport + 2));
            // Reset just one raw owner, leaving the cache untouched until push.
            expect(history[0].reset());
            for (std::size_t c = 0; c < Channels; ++c) expect(history[c].write(-.125f));
            mix(cache.pushAfterWrite(owners));
            rejectedRead(cache, owners, double(Cache::leftSupport + 2));
            const auto currentSession = cache.beginReadSession(owners);
            expect(bool(currentSession) && currentSession.validate());
            auto wrong = owners; wrong[0] = nullptr;
            mix(cache.pushAfterWrite(wrong));
            expect(!cache.pushAfterWrite(wrong));
            expect(currentSession.validate()); // Wrong-owner guard has no mutation.
            rejectedRead(cache, wrong, double(Cache::leftSupport + 1));
        }
    }
    expect(std::fesetround(callerRounding) == 0); setFpcr(callerFpcr);
}
} // namespace

DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t size) {
    if (trackAllocations) ++allocations;
    if (void* value = std::malloc(size ? size : 1)) return value;
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t size) { return ::operator new(size); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* value) noexcept { if (value && trackAllocations) ++frees; std::free(value); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* value) noexcept { ::operator delete(value); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* value, std::size_t) noexcept { ::operator delete(value); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* value, std::size_t) noexcept { ::operator delete(value); }

class FloatingEnvironment {
    std::fenv_t saved_{};
    std::uint64_t fpcr_ = 0;
#if defined(__aarch64__)
    std::uint64_t fpsr_ = 0;
#endif
public:
    FloatingEnvironment() : fpcr_(fpcr()) {
#if defined(__aarch64__)
        __asm__ volatile("mrs %0, fpsr" : "=r"(fpsr_));
#endif
        expect(std::feholdexcept(&saved_) == 0); // Explicit masked traps.
        expect(std::fesetround(FE_TONEAREST) == 0);
    }
    ~FloatingEnvironment() {
        (void)std::fesetenv(&saved_);
        setFpcr(fpcr_);
#if defined(__aarch64__)
        __asm__ volatile("msr fpsr, %0" :: "r"(fpsr_) : "memory");
#endif
    }
};

int main() {
    const auto initialFpcr = fpcr();
    const int initialRound = std::fegetround(), initialFlags = std::fetestexcept(FE_ALL_EXCEPT);
    {
    FloatingEnvironment environment;
    using namespace dsp_lab::runtime;
    // Full composition: double power basis, degree9, stereo64 taps, Estrin/NEON.
    using Power = CachedPower9History<CachedPower9Evaluation::estrinFma, CachedChebyshevBackend::neon>;
    using Portable = CachedPower9History<CachedPower9Evaluation::estrinFma, CachedChebyshevBackend::portableFma>;
    using Mono = CachedChebyshevHistory<9, CachedChebyshevPrecision::doubleFma, CachedChebyshevBackend::portableFma, 1>;
    using Three = CachedChebyshevHistory<9, CachedChebyshevPrecision::doubleFma, CachedChebyshevBackend::portableFma, 3>;
    using Float = CachedChebyshevHistory<9, CachedChebyshevPrecision::float32Fma, CachedChebyshevBackend::neon, 2>;
    expect(std::fesetround(FE_TONEAREST) == 0);
    exercise<Power, 2>("power-neon", 66, false);
    exercise<Power, 2>("power-neon-different-seams", 97, true);
    exercise<Portable, 2>("power-portable", 79, true);
    exercise<Mono, 1>("chebyshev-mono", 67, false);
    exercise<Three, 3>("chebyshev-three", 71, true);
    exercise<Float, 2, true>("chebyshev-float32", 73, true);
    expect(successfulPushes > 0 && successfulReads > 0);
    }
    expect(fpcr() == initialFpcr && std::fegetround() == initialRound);
    expect(std::fetestexcept(FE_ALL_EXCEPT) == initialFlags);
    // Exact compare_programs equality covers every status/value-bit/FE mask,
    // not merely the compact rolling checksum retained as a diagnostic below.
    for (std::size_t i = 0; i < observationCount; ++i)
        std::printf("%016llx\n", static_cast<unsigned long long>(observations[i]));
    std::printf("{\"checks\":%llu,\"successful_pushes\":%llu,\"successful_reads\":%llu,\"allocations\":%llu,\"frees\":%llu,\"digest\":\"%016llx\"}\n",
        static_cast<unsigned long long>(checks), static_cast<unsigned long long>(successfulPushes),
        static_cast<unsigned long long>(successfulReads), static_cast<unsigned long long>(allocations),
        static_cast<unsigned long long>(frees), static_cast<unsigned long long>(hash));
}
