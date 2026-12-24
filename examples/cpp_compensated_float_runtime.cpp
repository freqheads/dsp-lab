// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cstdio>
#include <memory>
int main() {
    namespace rt=dsp_lab::runtime;
    using Tracker=rt::NeumaierRollingYin<rt::RollingYinBackend::neon4,
                                      rt::RollingYinLagUpdate::deferred8>;
    Tracker tracker;
    rt::RollingYinConfig config;
    config.sampleRate=44100.;
    config.estimateCadence=29;
    tracker.prepare(config); // setup only; validates and may throw
    using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
    auto reader=std::make_unique<Reader>(); // large inline bank: setup lifetime
    if(!reader->prepare(1.,rt::SincPhaseInterpolation::linear))return 1;
    rt::CertifiedDelayHistory<float> left,right; // owners remain at stable addresses
    if(!left.prepare(128,8.f)||!right.prepare(131,8.f))return 2;
    for(unsigned n=0;n<132;++n) {
        if(!left.write(.25f)||!right.write(-.125f))return 3;
        tracker.push(.25);
    }
    std::array<double,2> output{};
    if(!reader->readCertifiedFloatHistoriesWithPolicy<rt::SincMixedPrecision::float32Fma,
            rt::SincMixedBackend::neon4,2>(
                std::array<const rt::CertifiedDelayHistory<float>*,2>{&left,&right},
                40.125,output))return 4;
    std::printf("prepared float reader; compiled tracker backend %d; left %.9g right %.9g\n",
                int(Tracker::compiledBackend()),output[0],output[1]);
}
