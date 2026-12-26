// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_fft_yin.hpp>
#include <iostream>
#include <memory>
int main() {
    namespace rt=dsp_lab::runtime;
    namespace ex=rt::experimental;
    rt::RollingYinConfig config;
    config.sampleRate=44100.;config.minHz=65.;config.maxHz=1000.;
    config.windowSamples=704;config.estimateCadence=29;config.silenceRms=1.e-5;
    ex::FftYinOptions base,options;
    base.curve.inputMagnitudeBound=1024.;
    base.curve.centering=ex::FftYinCentering::newestSample;
    base.curve.pairedMagnitudeRatio=16777216.;
    base.curve.pairDecline=ex::FftYinPairDeclineAction::independentTransforms;
    base.curve.literalPolicy=ex::FftYinLiteralPolicy::suspiciousLags;
    base.curve.literalPairBudget=16384;
    base.curve.nearZeroAbsolute=base.curve.nearZeroRelativeEnergy=1.e-12;
    // Explicit research trust decision; this does not certify approximation.
    base.uncertified=ex::FftYinUncertifiedCurveUse::diagnosticOptIn;
    if(!ex::configureFftYinOptions<8192,8192,4096>(config,base,options))return 1;
    // Large bounded storage is allocated during setup, never inside push().
    auto tracker=std::make_unique<ex::FftYinTracker<8192,8192,4096>>(options);
    tracker->prepare(config);
    unsigned queries=0;
    for(unsigned i=0;i<1412;++i)if(tracker->push(.25).updated)++queries;
    // Constant nonzero source: unvoiced zero-difference curve, RMS remains .25.
    std::cout<<tracker->requiredHistorySamples()<<' '<<queries<<' '<<tracker->result().rms<<'\n';
    return tracker->result().voiced?1:0;
}
