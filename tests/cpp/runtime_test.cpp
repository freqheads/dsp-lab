// SPDX-License-Identifier: MIT
// Mathematical/behavioral contracts independent of any plugin or vendor data.
#include <array>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <dsp_lab/runtime.hpp>
#include <limits>
#include <new>
namespace {
bool track = false;
std::size_t allocations = 0;
void check(bool ok, const char *message) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}
using namespace dsp_lab::runtime;
void fft() {
    constexpr double pi = 3.14159265358979323846;
    for (std::size_t n : {2, 8, 32, 128, 512}) {
        std::array<std::complex<double>, 512> data{}, original{}, roots{};
        std::array<int, 512> reverse{};
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = original[i] = {std::sin(double(i) * .123), std::cos(double(i) * .235)};
            std::size_t j = i, k = 0;
            for (std::size_t bit = n; bit > 1; bit >>= 1) {
                k = (k << 1) | (j & 1);
                j >>= 1;
            }
            reverse[i] = int(k);
        }
        for (std::size_t i = 0; i < n / 2; ++i)
            roots[i] = std::polar(1., -2 * pi * double(i) / double(n));
        fftBitReverse(data, n, reverse);
        fftButterflies(data, n, roots);
        for (std::size_t k = 0; k < n; ++k) {
            std::complex<double> dft{};
            for (std::size_t j = 0; j < n; ++j)
                dft += original[j] * std::polar(1., -2 * pi * double(k * j) / double(n));
            check(std::abs(dft - data[k]) < 2e-10, "FFT agrees with direct DFT");
        }
        fftBitReverse(data, n, reverse);
        fftButterflies(data, n, roots, true);
        for (std::size_t i = 0; i < n; ++i)
            check(std::abs(data[i] / double(n) - original[i]) < 1e-12,
                  "inverse unnormalized FFT round trip");
        if (n < 512)
            check(data[n] == std::complex<double>{}, "FFT leaves unused storage unchanged");
    }
}
template<int Size,class T> void fixedPlan(){
    dsp_lab::runtime::Radix2FFT<Size,T> plan;
    std::array<std::complex<T>,Size> values{},original{};
    for(int i=0;i<Size;++i)values[i]=original[i]={T(std::sin(i*.13)),T(std::cos(i*.27))};
    plan.run(values);
    constexpr double pi=3.14159265358979323846;
    const double tolerance=sizeof(T)==sizeof(float)?2e-5:2e-10;
    for(int k=0;k<Size;++k){std::complex<double> expected{};
        for(int j=0;j<Size;++j)expected+=std::complex<double>(original[j])*std::polar(1.,-2*pi*k*j/Size);
        check(std::abs(std::complex<double>(values[k])-expected)<tolerance,"fixed FFT plan agrees with direct DFT");}
    plan.run(values,true);
    for(int i=0;i<Size;++i)check(std::abs(values[i]-original[i])<tolerance,"fixed plan inverse includes 1/N normalization");
}
void smoothing() {
    check(smooth(0., 1., .5) == .5, "delta step");
    check(smooth(0., 1., 0.) == 0., "zero delta coefficient holds");
    check(smooth<double, SmoothingForm::decay>(0., 1., 0.) == 1., "zero decay snaps");
    check(smooth<float, SmoothingForm::fusedDecay, Settle::stagnation>(1.f, 2.f, 1.f) == 2.f,
          "explicit stagnation settling");
    check(smooth<double, SmoothingForm::delta, Settle::absoluteTolerance>(0., 1., .999, .01) == 1.,
          "absolute settling");
    check(elapsedDecay(.5, 0) == 1. && elapsedDecay(.5, 7) == .0078125,
          "elapsed decay frame count");
    check(asymmetricEnvelope(0., 1., .25, .5) == .25 && asymmetricEnvelope(1., 0., .25, .5) == .5,
          "asymmetric attack/release");
}
void filters() {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0, dcX = 0, dcY = 0;
    for (int i = 0; i < 1000; ++i) {
        const double x = i == 0 ? 1. : 0.;
        const auto y =
            biquadValue<BiquadArithmetic::sequential>(x, .25, .5, .25, 0., 0., x1, x2, y1, y2);
        check(y == (i == 0   ? .25
                    : i == 1 ? .5
                    : i == 2 ? .25
                             : 0.),
              "FIR impulse response through normalized biquad");
        check(y == biquadTransposed(x, .25, .5, .25, 0., 0., z1, z2), "DF1/DF2 agree on exact FIR");
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        check(std::abs(dcBlock(1., dcX, dcY, .9) - std::pow(.9, i)) < 1e-14,
              "DC rejection step response");
    }
    const float a = .123f, b = .234f, c = .345f, d = .456f, e = .567f;
    float expected = a * b;
    expected = std::fma(c, d, expected);
    expected = std::fma(d, e, expected);
    expected = std::fma(-e, a, expected);
    expected = std::fma(-b, c, expected);
    check(biquadValue<BiquadArithmetic::fused>(a, b, c, d, e, b, d, e, a, c) == expected,
          "explicit float FMA order");
}
void delays() {
    DelayLine<double> delay;
    check(delay.read(1.) == 0., "unprepared delay reads silence");
    delay.write(1.);
    delay.prepare(4);
    delay.write(.25);
    check(delay.read(1.) == .25, "read before write delay");
    check(delay.read(std::nextafter(1., 2.)) == .25, "sub-ULP wrap stays in storage");
    check(delay.read(std::numeric_limits<double>::quiet_NaN()) == .25, "nonfinite delay fallback");
    delay.write(.75);
    check(delay.read(1.5) == .5, "linear fractional interpolation");
    delay.reset();
    check(delay.read(1.) == 0., "reset clears delay");
    DelayLine<float> flushed(.01f), retained(0.f);
    flushed.prepare(8);
    retained.prepare(8);
    flushed.write(.001f);
    retained.write(.001f);
    check(flushed.read(1.f) == 0.f && retained.read(1.f) == .001f, "per-instance denormal policy");
    std::array<float, 4> buffer{};
    check(exchangeDelay(buffer, 2, 1.f) == 0.f && exchangeDelay(buffer, 2, 2.f) == 1.f,
          "caller-owned integer delay");
}
void dynamics() {
    const auto log = [](double x) { return std::log2(x); };
    const auto exp = [](double x) { return std::exp2(x); };
    check(compressorReduction(.1, .2, .1, log, exp) == 1., "below threshold gain unity");
    for (double inverse : {.1, .25, .5, 1.})
        check(std::abs(compressorReduction(.8, .2, inverse, log, exp) - std::pow(4., inverse - 1)) <
                  1e-14,
              "parameterized compression ratio");
    check(compressorReduction(1., 0., .1, log, exp) == 1., "invalid threshold contained");
    check(finiteSaturate(std::numeric_limits<double>::quiet_NaN()) == 0., "NaN containment");
    check(finiteSaturate(std::numeric_limits<double>::infinity()) ==
              std::numeric_limits<double>::max(),
          "overflow containment");
    for (double knee : {0., .25, .9, 1.})
        for (int i = 0; i <= 1000; ++i) {
            double x = i * .01, y = softClip(x, knee);
            check(y >= 0 && y <= 1.000000000000001 && y == -softClip(-x, knee),
                  "soft clipping bounded and odd");
            if (x < knee)
                check(y == x, "soft clipping preserves linear region");
        }
    check(rationalDrive(.5, 0., .12, 24., 2.) == .5, "zero drive is identity");
    check(rationalDrive(.5, .5, .12, 24., 2.) != rationalDrive(.5, .5, 0., 4., 0.),
          "drive scale parameters select distinct responses");
    check(stereoPeak(-.5, .25) == .5, "linked peak");
}
void limiters() {
    for (int scale : {1, 2, 4})
        for (int half : {8, 32})
            for (float ceiling : {.5f, .98855555f}) {
                PeakLimiter<> limiter;
                limiter.prepare(scale, ceiling, half);
                const int latency = 2 * scale * half;
                check(limiter.latencySamples() == latency, "explicit lookahead latency");
                for (int i = 0; i < latency + 8; ++i) {
                    float l = i == 0 ? .1f : 0.f, r = 0;
                    limiter.process(l, r);
                    check(l == (i == latency ? .1f : 0.f) && r == 0.f,
                          "quiet impulse arrives at exact reported latency");
                }
                limiter.prepare(scale, ceiling, half);
                for (int i = 0; i < 20000; ++i) {
                    float l = float(4 * std::sin(i * .17)), r = float(2 * std::cos(i * .31));
                    limiter.process(l, r);
                    check(std::abs(l) <= ceiling + 2e-6f && std::abs(r) <= ceiling + 2e-6f,
                          "stereo limiter respects ceiling");
                }
            }
    PeakLimiter<> limiter;
    limiter.prepare(1);
    const int latency = limiter.latencySamples();
    for (int bad : {0, -1, 5, std::numeric_limits<int>::max()}) {
        bool failed = false;
        try {
            limiter.prepare(bad);
        } catch (const std::invalid_argument &) {
            failed = true;
        }
        check(failed && limiter.latencySamples() == latency,
              "invalid window rejected before state mutation");
    }
    bool failed = false;
    try {
        limiter.prepare(1, std::numeric_limits<float>::quiet_NaN());
    } catch (const std::invalid_argument &) {
        failed = true;
    }
    check(failed, "nonfinite ceiling rejected");
    DelayLine<double> delay;
    delay.prepare(128);
    track = true;
    void *probe = ::operator new(8);
    track = false;
    ::operator delete(probe);
    check(allocations == 1, "allocation probe detects a deliberate allocation");
    allocations = 0;
    track = true;
    for (int i = 0; i < 10000; ++i) {
        float l = .1f, r = .2f;
        limiter.process(l, r);
        delay.write(delay.read(10.5) + .1);
    }
    track = false;
    check(allocations == 0, "prepared delay and limiter processing do not allocate");
}
} // namespace
// Keep the allocation hooks out of line. Besides preserving the probe boundary,
// this avoids optimizer diagnostics that infer malloc/free through replacement
// new/delete as mismatched allocation families on newer GCC releases.
#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_TEST_NOINLINE __attribute__((noinline))
#else
#define DSP_LAB_TEST_NOINLINE
#endif
DSP_LAB_TEST_NOINLINE void *operator new(std::size_t n) {
    if (track)
        ++allocations;
    if (void *p = std::malloc(n ? n : 1))
        return p;
    throw std::bad_alloc();
}
DSP_LAB_TEST_NOINLINE void operator delete(void *p) noexcept { std::free(p); }
DSP_LAB_TEST_NOINLINE void *operator new[](std::size_t n) { return ::operator new(n); }
DSP_LAB_TEST_NOINLINE void operator delete[](void *p) noexcept { ::operator delete(p); }
DSP_LAB_TEST_NOINLINE void operator delete(void *p, std::size_t) noexcept { std::free(p); }
DSP_LAB_TEST_NOINLINE void operator delete[](void *p, std::size_t) noexcept { std::free(p); }
int main() {
    fft();
    fixedPlan<32,float>();
    fixedPlan<128,double>();
    smoothing();
    filters();
    delays();
    dynamics();
    limiters();
    std::puts("runtime contracts passed");
}
