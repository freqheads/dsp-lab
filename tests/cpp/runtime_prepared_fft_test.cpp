// SPDX-License-Identifier: MIT
// Independent analytic/DFT witnesses; no complete-consumer or CPU claim.
#include <dsp_lab/runtime_prepared_fft.hpp>
#include <dsp_lab/runtime_fft.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <limits>
#include <new>
#include <type_traits>

#if defined(__GNUC__) || defined(__clang__)
#define PREPARED_FFT_NOINLINE __attribute__((noinline))
#else
#define PREPARED_FFT_NOINLINE
#endif

namespace {
bool trackAllocations = false;
std::size_t allocations = 0;
void check(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}
constexpr long double pi = 3.141592653589793238462643383279502884L;
template<class T> bool sameScalar(T a, T b) { return std::memcmp(&a, &b, sizeof(T)) == 0; }
template<class T> bool sameComplex(std::complex<T> a, std::complex<T> b) {
    return sameScalar(a.real(), b.real()) && sameScalar(a.imag(), b.imag());
}
template<class T, std::size_t N> bool sameBuffer(const std::array<std::complex<T>, N>& a,
                                               const std::array<std::complex<T>, N>& b) {
    for (std::size_t i = 0; i < N; ++i) if (!sameComplex(a[i], b[i])) return false;
    return true;
}
template<class T> long double distance(std::complex<T> a, std::complex<T> b) {
    return std::hypot(static_cast<long double>(a.real()) - b.real(),
                      static_cast<long double>(a.imag()) - b.imag());
}
template<class T> std::complex<long double> dftBin(const std::complex<T>* input,
                                                  std::size_t n, std::size_t bin,
                                                  bool inverse) {
    long double real = 0, imaginary = 0, realCorrection = 0, imaginaryCorrection = 0;
    for (std::size_t i = 0; i < n; ++i) {
        // Reduce the exact integer phase before conversion. On AArch64 macOS,
        // long double has double precision; a large unreduced angle otherwise
        // makes this oracle less accurate than the transform at N=8192.
        const auto phase = (i * bin) % n;
        const auto angle = (inverse ? 2 : -2) * pi * phase / n;
        const auto term = std::complex<long double>(input[i].real(), input[i].imag()) *
                          std::complex<long double>(std::cos(angle), std::sin(angle));
        // Compensate the direct sum as well: a plain sum of 8192 nearly equal
        // tone terms can accumulate more rounding than the FFT being checked.
        const auto realTerm = term.real() - realCorrection;
        const auto realNext = real + realTerm;
        realCorrection = (realNext - real) - realTerm;
        real = realNext;
        const auto imaginaryTerm = term.imag() - imaginaryCorrection;
        const auto imaginaryNext = imaginary + imaginaryTerm;
        imaginaryCorrection = (imaginaryNext - imaginary) - imaginaryTerm;
        imaginary = imaginaryNext;
    }
    const std::complex<long double> result(real, imaginary);
    return inverse ? result / static_cast<long double>(n) : result;
}
template<class T, std::size_t N> void fixture(std::array<std::complex<T>, N>& a, int kind) {
    std::uint32_t state = 0x517cc1b7U;
    for (std::size_t i = 0; i < N; ++i) {
        if (kind == 0) a[i] = i == 0 ? std::complex<T>(T(1), T(-.25)) : std::complex<T>{};
        else if (kind == 1) {
            const auto angle = 2 * pi * 7 * i / N;
            a[i] = {T(.4L * std::cos(angle)), T(.4L * std::sin(angle))};
        } else {
            state = state * 1664525U + 1013904223U;
            const auto real = T(state >> 8) / T(16777216) - T(.5);
            state = state * 1664525U + 1013904223U;
            const auto imag = T(state >> 8) / T(16777216) - T(.5);
            a[i] = {real, imag};
        }
    }
}
template<class T, std::size_t N, std::size_t Capacity>
void transforms(dsp_lab::runtime::PreparedRadix2FFT<Capacity, T>& prepared) {
    using Complex = std::complex<T>;
    const Complex sentinel(T(173.25), T(-91.5));
    std::array<Complex, Capacity> prefix{};
    std::array<Complex, N> input{}, fixedValues{};
    dsp_lab::runtime::Radix2FFT<static_cast<int>(N), T> fixed;
    std::size_t exactCases = 0;
    long double maximumFixedError = 0, maximumOracleError = 0, maximumRoundtripError = 0;
    const auto epsilon = static_cast<long double>(std::numeric_limits<T>::epsilon());
    const auto stages = std::log2(static_cast<long double>(N));
    // Declared absolute error bound: 32 epsilon log2(N) times input L1 norm,
    // divided by N for inverse. It applies to every checked scalar direction;
    // no gain, alignment, tolerance fitting or platform-dependent relaxation.
    for (int kind = 0; kind != 3; ++kind) {
        fixture(input, kind);
        long double l1 = 0;
        for (const auto value : input) l1 += std::abs(std::complex<long double>(value.real(), value.imag()));
        for (bool inverse : {false, true}) {
            prefix.fill(sentinel);
            std::copy(input.begin(), input.end(), prefix.begin());
            fixedValues = input;
            check(prepared.runPrefix(prefix, N, inverse), "prepared prefix transform accepts valid N");
            fixed.run(fixedValues, inverse);
            const auto bound = 32 * epsilon * stages * std::max(1.L, l1) / (inverse ? N : 1);
            bool exact = true;
            for (std::size_t i = 0; i < N; ++i) {
                const auto error = distance(prefix[i], fixedValues[i]);
                maximumFixedError = std::max(maximumFixedError, error);
                check(error <= bound, "prepared and fixed plans satisfy declared error bound");
                exact = exact && sameComplex(prefix[i], fixedValues[i]);
            }
            exactCases += exact;
            for (std::size_t i = N; i < prefix.size(); ++i)
                check(sameComplex(prefix[i], sentinel), "transform preserves every suffix sentinel bit");
            const std::array<std::size_t, 7> bins{0, 1, 7, N / 7, N / 2, N - 2, N - 1};
            for (const auto bin : bins) {
                const auto reference = dftBin(input.data(), N, bin, inverse);
                const auto error = std::abs(std::complex<long double>(prefix[bin].real(), prefix[bin].imag()) - reference);
                maximumOracleError = std::max(maximumOracleError, error);
                check(error <= bound, "prepared output agrees with independent long-double DFT bins");
            }
            if (kind == 0) for (std::size_t i = 0; i < N; ++i) {
                const auto expected = input[0] / T(inverse ? N : 1);
                check(distance(prefix[i], expected) <= bound, "impulse has constant analytic spectrum");
            }
            if (kind == 1) {
                const auto peak = inverse ? N - 7 : 7;
                const auto expected = inverse ? .4L : .4L * N;
                check(std::abs(static_cast<long double>(prefix[peak].real()) - expected) <= bound,
                      "complex tone peak has correct sign, bin and normalization");
                for (std::size_t i = 0; i < N; ++i) if (i != peak)
                    check(std::abs(prefix[i]) <= bound, "complex tone has no unintended analytic bins");
            }
        }
        prefix.fill(sentinel);
        std::copy(input.begin(), input.end(), prefix.begin());
        check(prepared.forward(prefix.data(), prefix.size(), N) &&
              prepared.inverse(prefix.data(), prefix.size(), N), "pointer prefix forward/inverse work");
        const auto roundtripBound = 64 * epsilon * stages * std::max(1.L, l1) / N;
        for (std::size_t i = 0; i < N; ++i) {
            const auto error = distance(prefix[i], input[i]);
            maximumRoundtripError = std::max(maximumRoundtripError, error);
            check(error <= roundtripBound, "prefix round trip satisfies declared error bound");
        }
        for (std::size_t i = N; i < prefix.size(); ++i)
            check(sameComplex(prefix[i], sentinel), "round trip preserves suffix sentinel bits");
        // A genuinely N-object array is accepted through its pointer and length;
        // this exercises the storage contract without casting array types.
        fixedValues = input;
        check(prepared.forward(fixedValues.data(), fixedValues.size(), N) &&
              prepared.inverse(fixedValues.data(), fixedValues.size(), N), "exact-length pointer buffer works");
    }
    std::printf("precision=%s capacity=%zu N=%zu fixed_exact_cases=%zu/6 fixed_max_abs=%.12Lg dft_max_abs=%.12Lg roundtrip_max_abs=%.12Lg\n",
        std::is_same<T, float>::value ? "float" : "double", Capacity, N, exactCases,
        maximumFixedError, maximumOracleError, maximumRoundtripError);
}
template<class T> void allSizes() {
    dsp_lab::runtime::PreparedRadix2FFT<4096, T> plan;
    check(plan.prepare(4096), "one maximum-size preparation succeeds");
    transforms<T, 64>(plan); transforms<T, 128>(plan); transforms<T, 256>(plan);
    transforms<T, 512>(plan); transforms<T, 1024>(plan); transforms<T, 2048>(plan);
    transforms<T, 4096>(plan);
    using Larger = dsp_lab::runtime::PreparedRadix2FFT<8192, T>;
    static_assert(sizeof(Larger) <= 8192 * sizeof(std::size_t) +
                  4096 * sizeof(typename Larger::Complex) + 4 * sizeof(std::size_t),
                  "prepared FFT owns only bounded tables and small bookkeeping");
    Larger larger;
    check(larger.prepare(8192), "8192-capacity plan prepares once");
    transforms<T, 4096>(larger); transforms<T, 8192>(larger);
}
using FailurePlan = dsp_lab::runtime::PreparedRadix2FFT<4096, double>;
using FailureValues = std::array<FailurePlan::Complex, 4096>;
// A before/after state witness must use the same numerical call boundary.
// Separate inlined FFT calls can receive different legal complex-arithmetic
// contraction under default/fast policies, even when every table bit is equal.
// Keep the exact-output assertion; do not globally disable contraction.
PREPARED_FFT_NOINLINE bool failureForward(const FailurePlan& plan,
                                         FailureValues& values,
                                         std::size_t logicalSize) {
    return plan.forward(values, logicalSize);
}
template<class T> auto objectBytes(const T& value) {
    static_assert(std::is_trivially_copyable<T>::value,
                  "object-representation witness requires trivially copyable state");
    std::array<unsigned char, sizeof(T)> result{};
    std::memcpy(result.data(), &value, sizeof(T));
    return result;
}
void failures() {
    using Plan = FailurePlan;
    using Complex = Plan::Complex;
    static_assert(Plan::capacity() == 4096, "capacity is constexpr");
    Plan plan;
    std::array<Complex, 4096> values{};
    for (std::size_t i = 0; i < values.size(); ++i) values[i] = {double(i), -double(i)};
    const auto saved = values;
    check(!plan.prepared() && plan.size() == 0, "default plan is unprepared");
    check(!plan.run(values) && !plan.runPrefix(values, 64) && sameBuffer(values, saved),
          "unprepared full/prefix runs preserve buffer");
    for (std::size_t n : {0U, 1U, 3U, 63U, 4095U, 4097U, 8192U}) {
        check(!plan.prepare(n) && !plan.prepared(), "invalid first preparation preserves unprepared state");
    }
    check(plan.prepare(4096) && plan.prepared() && plan.size() == 4096, "plan prepares maximum");
    const auto preparedBytes = objectBytes(plan);
    auto changedPlan = plan;
    check(changedPlan.prepare(128) && objectBytes(changedPlan) != preparedBytes,
          "plan object-representation witness detects a real setup change");
    auto control = values;
    check(failureForward(plan, control, 128), "failure control transform runs");
    for (std::size_t n : {0U, 1U, 3U, 63U, 4095U, 4097U, 8192U}) {
        check(!plan.prepare(n) && plan.size() == 4096, "invalid preparation keeps previous size");
        check(objectBytes(plan) == preparedBytes, "invalid preparation preserves every plan representation bit");
        auto candidate = saved;
        check(failureForward(plan, candidate, 128) && sameBuffer(candidate, control), "invalid preparation keeps previous tables exactly");
        check(!plan.runPrefix(values, n) && !plan.runPrefix(values, n, true) && sameBuffer(values, saved),
              "invalid prefix forward/inverse preserve every buffer bit");
    }
    check(!plan.runPrefix(values.data(), 63, 64) && sameBuffer(values, saved), "undersized prefix run preserves buffer");
    check(!plan.run(values.data(), 4095) && sameBuffer(values, saved), "undersized default run preserves buffer");
    check(!plan.run(nullptr, 4096) && !plan.runPrefix(nullptr, 64, 64), "null buffer rejected");
    check(!plan.runPrefix(values, std::numeric_limits<std::size_t>::max()) && sameBuffer(values, saved),
          "maximal invalid length rejected without overflow or writes");
    // Changing preparation is setup-only and shrinks the accepted prefix bound.
    check(plan.prepare(128) && plan.size() == 128, "plan can reprepare smaller size");
    check(!plan.forward(values, 256) && sameBuffer(values, saved), "prefix cannot exceed current prepared size");
    auto defaultPath = values, explicitPath = values;
    check(plan.forward(defaultPath) && plan.forward(explicitPath, 128) && sameBuffer(defaultPath, explicitPath),
          "default run uses prepared size and identical prefix semantics");
    plan.reset();
    check(!plan.prepared() && plan.size() == 0 && !plan.inverse(values) && sameBuffer(values, saved),
          "reset invalidates preparation without mutating caller samples");
    check(plan.prepare(64) && plan.forward(values) && plan.inverse(values), "reset plan can prepare and run again");
    // Small accepted sizes exercise the bit-reversal shift extremes as well.
    check(plan.prepare(4096), "small-prefix control prepares");
    for (std::size_t n : {2U, 4U, 8U, 16U, 32U}) {
        values = saved;
        check(plan.forward(values, n) && plan.inverse(values, n), "small valid prefix transforms run");
        for (std::size_t i = n; i < values.size(); ++i)
            check(sameComplex(values[i], saved[i]), "small prefix preserves suffix");
    }
}
void noAllocation() {
    using Plan = dsp_lab::runtime::PreparedRadix2FFT<8192, float>;
    Plan plan;
    std::array<Plan::Complex, 8192> values{};
    trackAllocations = true; void* positive = ::operator new(8); trackAllocations = false;
    ::operator delete(positive);
    check(allocations == 1, "allocation counter positive control"); allocations = 0;
    bool ok = true;
    trackAllocations = true;
    ok = plan.prepare(8192);
    for (int repeat = 0; repeat < 8; ++repeat) for (std::size_t n = 2; n <= 8192; n *= 2)
        ok = plan.forward(values, n) && plan.inverse(values, n) && ok;
    plan.reset();
    ok = !plan.forward(values) && plan.prepare(64) && plan.run(values) && ok;
    trackAllocations = false;
    check(ok && allocations == 0, "prepare/reset/default/prefix runs allocate no memory");
}
}
PREPARED_FFT_NOINLINE void* operator new(std::size_t n) {
    if (trackAllocations) ++allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
PREPARED_FFT_NOINLINE void* operator new[](std::size_t n) { return ::operator new(n); }
PREPARED_FFT_NOINLINE void operator delete(void* p) noexcept { std::free(p); }
PREPARED_FFT_NOINLINE void operator delete[](void* p) noexcept { std::free(p); }
PREPARED_FFT_NOINLINE void operator delete(void* p, std::size_t) noexcept { std::free(p); }
PREPARED_FFT_NOINLINE void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
int main() {
    allSizes<float>(); allSizes<double>(); failures(); noAllocation();
    std::puts("Prepared prefix FFT contracts passed");
}
