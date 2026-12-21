// SPDX-License-Identifier: MIT
// Standalone C++17: one mechanism can serve distinct signal/control needs.
#include <cstdio>
#include <dsp_lab/runtime.hpp>
int main() {
    namespace rt = dsp_lab::runtime;
    const float sampleControl = rt::smooth(0.f, 1.f, .01f);
    const float fusedControl =
        rt::smooth<float, rt::SmoothingForm::fusedDecay, rt::Settle::stagnation>(0.f, 1.f, .99f);
    const double synthControl =
        rt::smooth<double, rt::SmoothingForm::delta, rt::Settle::absoluteTolerance>(0., 1., .01,
                                                                                    1e-12);
    rt::DelayLine<double> chorusDelay(1e-20), exactDelay(0.);
    chorusDelay.prepare(64);
    exactDelay.prepare(64);
    chorusDelay.write(.5);
    exactDelay.write(.5);
    // The same fixed plan is reusable across independent signal buffers.
    rt::Radix2FFT<8, float> fft;
    std::array<std::complex<float>, 8> spectrum{};
    spectrum[0] = {1.f, 0.f};
    fft.run(spectrum);
    fft.run(spectrum, true); // Includes inverse 1/N scaling.
    if (std::abs(spectrum[0] - std::complex<float>(1.f, 0.f)) > 1e-6f)
        return 1;
    rt::PeakLimiter<> shortGuard, longGuard;
    shortGuard.prepare(1, .95f, 16); // 32 samples of audio delay.
    longGuard.prepare(2, .8f, 32);   // 128 samples of audio delay.
    float left = .5f, right = -.25f;
    shortGuard.process(left, right);
    std::printf("controls: %.6f %.6f %.6f; delays: %.2f %.2f; latency: %d %d\n",
                double(sampleControl), double(fusedControl), synthControl, chorusDelay.read(1.),
                exactDelay.read(1.), shortGuard.latencySamples(), longGuard.latencySamples());
}
