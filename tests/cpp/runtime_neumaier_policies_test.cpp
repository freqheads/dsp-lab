// Public independent pitch-policy API, storage and schedule contracts.
#include <dsp_lab/runtime_pitch_neumaier.hpp>
#include <type_traits>
namespace rt = dsp_lab::runtime;
using Scalar = rt::NeumaierRollingYin<rt::RollingYinBackend::scalar>;
using Neon = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4>;
using TwoSum = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4TwoSum>;
using Separate = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoA>;
using DeferredScalar = rt::NeumaierRollingYin<rt::RollingYinBackend::scalar, rt::RollingYinLagUpdate::deferred8>;
using DeferredNeon = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4, rt::RollingYinLagUpdate::deferred8>;
using DeferredSeparate = rt::NeumaierRollingYin<rt::RollingYinBackend::neon4SoA, rt::RollingYinLagUpdate::deferred8>;
static_assert(std::is_same<Scalar, rt::NeumaierRollingYin<>>::value);
static_assert(static_cast<int>(rt::RollingYinBackend::scalar) == 0);
static_assert(static_cast<int>(rt::RollingYinBackend::neon4) == 1);
static_assert(static_cast<int>(rt::RollingYinBackend::neon4TwoSum) == 2);
static_assert(static_cast<int>(rt::RollingYinBackend::neon4SoA) == 3);
static_assert(Scalar::lagStoragePolicy == rt::RollingYinLagStorage::interleaved);
static_assert(Neon::lagStoragePolicy == rt::RollingYinLagStorage::interleaved);
static_assert(TwoSum::lagStoragePolicy == rt::RollingYinLagStorage::interleaved);
static_assert(Separate::lagStoragePolicy == rt::RollingYinLagStorage::separate);
static_assert(TwoSum::maximumPendingSamples == 0);
static_assert(DeferredSeparate::maximumPendingSamples == 7);
static_assert(sizeof(TwoSum) == sizeof(Neon) && alignof(TwoSum) == alignof(Neon));
static_assert(std::is_nothrow_move_constructible<Separate>::value);
static_assert(std::is_nothrow_move_assignable<Separate>::value);
static_assert(!std::is_copy_constructible<Separate>::value);
#if defined(__aarch64__)
static_assert(TwoSum::compiledBackend() == rt::RollingYinBackend::neon4TwoSum);
static_assert(Separate::compiledBackend() == rt::RollingYinBackend::neon4);
#else
static_assert(TwoSum::compiledBackend() == rt::RollingYinBackend::scalar);
static_assert(Separate::compiledBackend() == rt::RollingYinBackend::scalar);
#endif

template<class Tracker> void exercise() {
    Tracker tracker;
    rt::RollingYinConfig config;
    tracker.prepare(config);
    tracker.push(.125);
    (void)tracker.result();
    (void)tracker.differenceAtLag(1);
    (void)tracker.normalizedDifferenceAtLag(1);
    tracker.flushPendingLagSums();
    rt::RollingYinNegativeDifferenceStatistics statistics;
    tracker.applyNegativeDifferencePolicy(rt::RollingYinNegativeDifferencePolicy::none,
        statistics, nullptr, 0, 0);
    Tracker moved(static_cast<Tracker&&>(tracker));
    tracker = static_cast<Tracker&&>(moved);
    tracker.reset();
}
#if defined(TEST_TWOSUM_REJECT_DEFERRED)
static_assert(sizeof(rt::NeumaierRollingYin<rt::RollingYinBackend::neon4TwoSum,
    rt::RollingYinLagUpdate::deferred8>) != 0);
#endif
#if defined(TEST_REJECT_UNKNOWN_BACKEND)
static_assert(sizeof(rt::NeumaierRollingYin<static_cast<rt::RollingYinBackend>(6)>) != 0);
#endif
int main() {
    exercise<Scalar>(); exercise<Neon>(); exercise<TwoSum>(); exercise<Separate>();
    exercise<DeferredScalar>(); exercise<DeferredNeon>(); exercise<DeferredSeparate>();
}
