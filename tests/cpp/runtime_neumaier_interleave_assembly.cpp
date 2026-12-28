// SPDX-License-Identifier: MIT
// Compile-only inspection wrappers. No signal, timing or device execution.
#include "runtime_neumaier_negative_repair_access.hpp"
using SerialReplay=NeumaierRollingYin<RollingYinBackend::neon4SoATwoSum,
    RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>;
using FourReplay=NeumaierRollingYin<RollingYinBackend::neon4SoATwoSumInterleaved4,
    RollingYinLagUpdate::deferred8,RollingYinStartupLagUpdate::deferred8>;
#if defined(__aarch64__)
extern "C" __attribute__((noinline)) void serial_four(SerialReplay* tracker,std::size_t lag,
        const double* newest,const double* oldest) {
    tracker->replaySeparatePair(lag,newest,oldest);
    tracker->replaySeparatePair(lag+2,newest,oldest);
}
extern "C" __attribute__((noinline)) void interleaved_four(FourReplay* tracker,std::size_t lag,
        const double* newest,const double* oldest) {
    tracker->replaySeparateFour<true>(lag,newest,oldest);
}
#endif
extern "C" __attribute__((noinline)) void serial_flush(SerialReplay* tracker) {
    tracker->flushPendingLagSums();
}
extern "C" __attribute__((noinline)) void interleaved_flush(FourReplay* tracker) {
    tracker->flushPendingLagSums();
}
