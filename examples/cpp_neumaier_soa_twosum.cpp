// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <cfenv>
#include <cmath>
#include <cstdio>
namespace rt=dsp_lab::runtime;
using Tracker=rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoATwoSum,
    rt::RollingYinLagUpdate::deferred8,rt::RollingYinStartupLagUpdate::deferred8>;
int main(){
    // Caller supplies masked traps and a qualified FZ environment; no mode change.
    if(std::fegetround()!=FE_TONEAREST)return 1;
    rt::RollingYinConfig config;config.sampleRate=44100;config.minHz=65;
    config.maxHz=1000;config.windowSamples=704;config.estimateCadence=29;
    Tracker tracker;tracker.prepare(config); // Allocation outside processing.
    std::uint64_t first=0;
    for(std::size_t callback=0;callback<32;++callback)
        for(std::size_t frame=0;frame<128;++frame){
            const auto n=callback*128+frame;
            const double sample=(double(int((n*73)%257))-128.)/1024.;
            const auto result=tracker.push(sample);
            if(result.ready&&!first)first=result.samplesSeen;
        }
    // Observe without callback-end flushing or changing the estimate clock.
    if(!tracker.ready()||!std::isfinite(tracker.differenceAtLag(tracker.minimumLag())))return 2;
    std::printf("{\"requested\":%d,\"compiled\":%d,\"storage\":%d,\"lag_update\":%d,\"startup_update\":%d,\"pending_max\":%zu,\"required_history\":%zu,\"first_ready\":%llu,\"samples_seen\":%llu}\n",
        int(Tracker::requestedBackend),int(Tracker::compiledBackend()),int(Tracker::lagStoragePolicy),
        int(Tracker::lagUpdatePolicy),int(Tracker::startupLagUpdatePolicy),Tracker::maximumPendingSamples,
        tracker.requiredHistorySamples(),static_cast<unsigned long long>(first),
        static_cast<unsigned long long>(tracker.result().samplesSeen));
}
