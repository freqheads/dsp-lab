// SPDX-License-Identifier: MIT
// Public source contracts: no coefficient values, object layout or Git oracle.
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace coordinate_view_contract {
namespace rt = dsp_lab::runtime;
using Reader = rt::FloatStoredSincReader<double, 64, 1024, 256>;
constexpr auto precision = rt::SincMixedPrecision::float32Fma;

// Deduce Owner from the selected overload. Casting to a View member pointer
// would permit base-to-derived conversion and hide inherited public methods.
template<class Method> struct MethodType { using type = Method; };
template<class Sample, class Owner>
MethodType<bool (Owner::*)(const rt::DelayLine<Sample>&, std::size_t, double,
                          double&) const noexcept>
historyType(bool (Owner::*)(const rt::DelayLine<Sample>&, std::size_t, double,
                           double&) const noexcept);
template<class Sample, class Owner>
MethodType<bool (Owner::*)(const Sample*, std::size_t, double, double&) const noexcept>
periodicType(bool (Owner::*)(const Sample*, std::size_t, double, double&) const noexcept);
template<class Sample, class Owner>
MethodType<bool (Owner::*)(const std::array<const rt::DelayLine<Sample>*, 2>&,
                          const std::array<std::size_t, 2>&, double,
                          std::array<double, 2>&) const noexcept>
historiesType(bool (Owner::*)(const std::array<const rt::DelayLine<Sample>*, 2>&,
                             const std::array<std::size_t, 2>&, double,
                             std::array<double, 2>&) const noexcept);

// The accidental third bool policy parameter was observable public API drift.
// Keep that opt-in separate from the original two-parameter coordinate view.
template<class R, rt::SincGeometryPolicy G, rt::SincPeriodicWrapPolicy W, class = void>
struct AcceptsThirdPolicy : std::false_type {};
template<class R, rt::SincGeometryPolicy G, rt::SincPeriodicWrapPolicy W>
struct AcceptsThirdPolicy<R, G, W,
    std::void_t<typename R::template CoordinatePolicyView<G, W, false>>>
    : std::true_type {};

template<class R, rt::SincGeometryPolicy G, rt::SincPeriodicWrapPolicy W, class = void>
struct CanMakeView : std::false_type {};
template<class R, rt::SincGeometryPolicy G, rt::SincPeriodicWrapPolicy W>
struct CanMakeView<R, G, W,
    std::void_t<decltype(std::declval<R>().template withCoordinatePolicies<G, W>())>>
    : std::true_type {};

template<class View, rt::SincMixedBackend Backend>
struct PublicMethods {
    using Epoch = std::uint32_t;
    using HistoryDouble = bool (View::*)(const rt::DelayLine<double>&,
        std::size_t, double, double&) const noexcept;
    using HistoryFloat = bool (View::*)(const rt::DelayLine<float>&,
        std::size_t, double, double&) const noexcept;
    using PeriodicDouble = bool (View::*)(const double*, std::size_t, double,
        double&) const noexcept;
    using PeriodicFloat = bool (View::*)(const float*, std::size_t, double,
        double&) const noexcept;
    using HistoriesDouble = bool (View::*)(
        const std::array<const rt::DelayLine<double>*, 2>&,
        const std::array<std::size_t, 2>&, double, std::array<double, 2>&) const noexcept;
    using HistoriesFloat = bool (View::*)(
        const std::array<const rt::DelayLine<float>*, 2>&,
        const std::array<std::size_t, 2>&, double, std::array<double, 2>&) const noexcept;
    using CertifiedPeriodic = bool (View::*)(
        const std::array<const rt::CertifiedFloatPeriodicTable<512, Epoch>*, 2>&,
        double, std::array<double, 2>&) const noexcept;
    using CertifiedHistory = bool (View::*)(const rt::CertifiedDelayHistory<float, Epoch>&,
        double, double&) const noexcept;
    using CertifiedHistories = bool (View::*)(
        const std::array<const rt::CertifiedDelayHistory<float, Epoch>*, 2>&,
        double, std::array<double, 2>&) const noexcept;

    // One static template and all 13 original nonstatic declarations. Types
    // include return/argument types, const/noexcept and the declaring class.
    static_assert(std::is_same_v<decltype(&View::template compiledBackend<Backend>),
        rt::SincMixedBackend (*)() noexcept>);
    static_assert(View::template compiledBackend<Backend>() ==
        Reader::template compiledBackend<Backend>());
    static_assert(std::is_same_v<typename decltype(historyType<double>(
        &View::readHistory))::type, HistoryDouble>);
    static_assert(std::is_same_v<typename decltype(historyType<float>(
        &View::readHistory))::type, HistoryFloat>);
    static_assert(std::is_same_v<typename decltype(periodicType<double>(
        &View::readPeriodic))::type, PeriodicDouble>);
    static_assert(std::is_same_v<typename decltype(periodicType<float>(
        &View::readPeriodic))::type, PeriodicFloat>);
    static_assert(std::is_same_v<typename decltype(historyType<double>(
        &View::template readHistoryWithPolicy<precision, Backend>))::type, HistoryDouble>);
    static_assert(std::is_same_v<typename decltype(historyType<float>(
        &View::template readHistoryWithPolicy<precision, Backend>))::type, HistoryFloat>);
    static_assert(std::is_same_v<typename decltype(historiesType<double>(
        &View::template readHistoriesWithPolicy<precision, Backend, 2>))::type, HistoriesDouble>);
    static_assert(std::is_same_v<typename decltype(historiesType<float>(
        &View::template readHistoriesWithPolicy<precision, Backend, 2>))::type, HistoriesFloat>);
    static_assert(std::is_same_v<typename decltype(periodicType<double>(
        &View::template readPeriodicWithPolicy<precision, Backend>))::type, PeriodicDouble>);
    static_assert(std::is_same_v<typename decltype(periodicType<float>(
        &View::template readPeriodicWithPolicy<precision, Backend>))::type, PeriodicFloat>);
    static_assert(std::is_same_v<decltype(
        &View::template readCertifiedFloatPeriodicsWithPolicy<precision, Backend, 2, 512, Epoch>),
        CertifiedPeriodic>);
    static_assert(std::is_same_v<decltype(
        &View::template readCertifiedFloatHistoryWithPolicy<precision, Backend, Epoch>),
        CertifiedHistory>);
    static_assert(std::is_same_v<decltype(
        &View::template readCertifiedFloatHistoriesWithPolicy<precision, Backend, 2, Epoch>),
        CertifiedHistories>);
    static constexpr bool checked = true;
};

template<rt::SincGeometryPolicy Geometry, rt::SincPeriodicWrapPolicy Wrap>
struct CoordinateView {
    using View = typename Reader::template CoordinatePolicyView<Geometry, Wrap>;
    static_assert(!AcceptsThirdPolicy<Reader, Geometry, Wrap>::value);
    static_assert(std::is_same_v<decltype(std::declval<const Reader&>()
        .template withCoordinatePolicies<Geometry, Wrap>()), View>);
    static_assert(noexcept(std::declval<const Reader&>()
        .template withCoordinatePolicies<Geometry, Wrap>()));
    static_assert(CanMakeView<Reader&, Geometry, Wrap>::value);
    static_assert(!CanMakeView<Reader&&, Geometry, Wrap>::value);
    static_assert(!CanMakeView<const Reader&&, Geometry, Wrap>::value);

    // A view is copied as a nonowning borrow, created through the reader only.
    // These are language-level traits; no size, alignment or mangled names.
    static_assert(!std::is_default_constructible_v<View>);
    static_assert(!std::is_constructible_v<View, const Reader&>);
    static_assert(std::is_trivially_copy_constructible_v<View>);
    static_assert(std::is_nothrow_copy_constructible_v<View>);
    static_assert(std::is_trivially_move_constructible_v<View>);
    static_assert(std::is_nothrow_move_constructible_v<View>);
    static_assert(!std::is_copy_assignable_v<View>);
    static_assert(!std::is_move_assignable_v<View>);
    static_assert(std::is_trivially_copyable_v<View>);
    static_assert(std::is_trivially_destructible_v<View>);
    static_assert(std::is_nothrow_destructible_v<View>);
    static_assert(PublicMethods<View, rt::SincMixedBackend::portableFma>::checked);
    static_assert(PublicMethods<View, rt::SincMixedBackend::neon4>::checked);
    static constexpr bool checked = true;
};

static_assert(CoordinateView<rt::SincGeometryPolicy::legacyLongDouble,
    rt::SincPeriodicWrapPolicy::legacyFmod>::checked);
static_assert(CoordinateView<rt::SincGeometryPolicy::legacyLongDouble,
    rt::SincPeriodicWrapPolicy::skipWrappedNormal>::checked);
static_assert(CoordinateView<rt::SincGeometryPolicy::exactIntegerWhenAvailable,
    rt::SincPeriodicWrapPolicy::legacyFmod>::checked);
static_assert(CoordinateView<rt::SincGeometryPolicy::exactIntegerWhenAvailable,
    rt::SincPeriodicWrapPolicy::skipWrappedNormal>::checked);
} // namespace coordinate_view_contract

// CMake's contract-test target links this TU; all checks happen at compile time.
int main() { return 0; }
