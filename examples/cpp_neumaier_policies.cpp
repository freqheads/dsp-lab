// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstdio>
#include <type_traits>

namespace rt = dsp_lab::runtime;
using TwoSum = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4TwoSum,
    rt::RollingYinLagUpdate::eager>;
using Separate = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoA,
    rt::RollingYinLagUpdate::deferred8>;
static_assert(std::is_same<rt::NeumaierRollingYin<>,
    rt::NeumaierRollingYin<rt::RollingYinBackend::scalar,
        rt::RollingYinLagUpdate::eager>>::value);
static_assert(static_cast<int>(rt::RollingYinBackend::scalar) == 0);
static_assert(static_cast<int>(rt::RollingYinBackend::neon4) == 1);
static_assert(static_cast<int>(rt::RollingYinBackend::neon4TwoSum) == 2);
static_assert(static_cast<int>(rt::RollingYinBackend::neon4SoA) == 3);
static_assert(TwoSum::lagStoragePolicy == rt::RollingYinLagStorage::interleaved);
static_assert(Separate::lagStoragePolicy == rt::RollingYinLagStorage::separate);
static_assert(TwoSum::maximumPendingSamples == 0);
static_assert(Separate::maximumPendingSamples == 7);

template<class Tracker> bool demonstrate(const char* name) {
    rt::RollingYinConfig config;
    config.sampleRate = 44100.;
    config.minHz = 65.;
    config.maxHz = 1000.;
    config.windowSamples = 704;
    config.estimateCadence = 29;
    Tracker tracker;
    tracker.prepare(config); // Allocate/validate outside processing.
    std::array<double, 128> callback{};
    for (std::size_t block = 0; block < 32; ++block) {
        for (std::size_t frame = 0; frame < callback.size(); ++frame) {
            const auto n = block * callback.size() + frame;
            // Deterministic diagnostics only; no audio output is produced.
            callback[frame] = (static_cast<double>((n * 73) % 257) - 128.) / 1024.;
        }
        for (const double sample : callback) tracker.push(sample);
        // Observe tracker.result() here without changing the publication clock.
        // Do not flush at callback boundaries: deferred8 keeps its own schedule.
    }
    const auto result = tracker.result();
    if (!result.ready || !std::isfinite(result.rms)) return false;
    std::printf("%s requested=%d compiled=%d storage=%d pendingMax=%zu seen=%llu ready=%d\n",
        name, static_cast<int>(Tracker::requestedBackend),
        static_cast<int>(Tracker::compiledBackend()),
        static_cast<int>(Tracker::lagStoragePolicy), Tracker::maximumPendingSamples,
        static_cast<unsigned long long>(result.samplesSeen), result.ready);
    tracker.reset();
    return true;
}

int main() {
    // Caller supplies masked traps and a qualified FZ policy. This example
    // checks RNE and never changes the floating-point environment.
    if (std::fegetround() != FE_TONEAREST) return 1;
    if (!demonstrate<TwoSum>("interleaved-eager-twosum")) return 2;
    if (!demonstrate<Separate>("separate-deferred8-neumaier")) return 3;
}
