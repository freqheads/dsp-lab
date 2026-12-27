// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_resampling.hpp>
#include <dsp_lab/runtime_certified_history.hpp>
#include <dsp_lab/runtime_certified_periodic.hpp>
#include <dsp_lab/runtime_resampling_coordinates.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cfenv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif

namespace dsp_lab::runtime {

// Explicit opt-in policies. Existing strict readers/calls/defaults are unchanged.
enum class SincMixedPrecision { float32Fma };
enum class SincMixedBackend { portableFma, neon4 };

// Explicit setup + processing contract; never changes the process FP mode.
// Prepared subtraction is valid only while FE_TONEAREST remains selected.
enum class SincFloatDeltaPolicy { roundToNearestLifetime };
template<class T, std::size_t Taps, std::size_t Phases, std::size_t PreparedPhases>
class PreparedFloatDeltaSincReader;

// Setup only, under FE_TONEAREST and ordinary IEEE non-fast-math semantics.
// Reject tiny differences before binary32 subtraction, independently of FTZ.
// Failure preserves output. FP exception timing is deliberately not preserved.
inline bool prepareFloatNormalOrZeroDelta(float first,float second,float& output) noexcept {
    const auto normalOrZero=[](float x) noexcept {
        std::uint32_t bits;std::memcpy(&bits,&x,sizeof(bits));bits&=0x7fffffffU;
        return bits==0 || (bits>=0x00800000U && bits<0x7f800000U);
    };
    if(!normalOrZero(first) || !normalOrZero(second))return false;
    // Cancellation near the binary32 tiny boundary is exact in binary64
    // (Sterbenz); wider exponent gaps cannot create a tiny difference.
    const double difference=double(second)-double(first);
    const double magnitude=std::abs(difference);
    if(magnitude!=0. && (magnitude<double(std::numeric_limits<float>::min()) ||
                         magnitude>double(std::numeric_limits<float>::max())))return false;
    const float next=second-first;
    if(!normalOrZero(next))return false;
    output=next;return true;
}

namespace detail {
template<std::size_t Taps,std::size_t Phases>
struct SincPreparedFloatDeltaBank {
    std::array<float,Phases*Taps> values{};
    bool ready=false;
};
template<bool Prepared,class Bank> struct SincFloatDeltaViewStorage {};
template<class Bank> struct SincFloatDeltaViewStorage<true,Bank> {
    explicit SincFloatDeltaViewStorage(const Bank& bank) noexcept:bank_(&bank){}
    const Bank* bank_;
};
} // namespace detail


// Explicit table-storage boundary. Finite normal-or-zero values narrow once;
// unsupported values leave the caller's destination unchanged. The caller
// stages a complete table before publishing it. No FTZ/rounding mode is changed.
inline bool narrowFloatNormalOrZero(double input,float& output) noexcept {
    std::uint64_t source,low,high;
    const double minimum=std::numeric_limits<float>::min();
    const double maximum=std::numeric_limits<float>::max();
    std::memcpy(&source,&input,sizeof(source));
    std::memcpy(&low,&minimum,sizeof(low));std::memcpy(&high,&maximum,sizeof(high));
    const auto magnitude=source&0x7fffffffffffffffULL;
    // Bit checks keep underflow/nonfinite routing independent of FTZ arithmetic.
    if(magnitude==0){const std::uint32_t zero=std::uint32_t(source>>32)&0x80000000U;
        std::memcpy(&output,&zero,sizeof(zero));return true;}
    if(magnitude<low || magnitude>high)return false;
    const float next=static_cast<float>(input);
    std::uint32_t bits;std::memcpy(&bits,&next,sizeof(bits));bits&=0x7fffffffU;
    if(bits!=0 && (bits<0x00800000U || bits>=0x7f800000U))return false;
    output=next;return true;
}

// Separate prepared object: legacy readers keep their exact bank/storage/reads.
// Preparation retains the double design and normalization, then narrows once.
// The double bank is retained solely for complete-call exceptional fallback.
template<class T = double, std::size_t Taps = 64, std::size_t Phases = 1024,
         std::size_t PreparedPhases = Phases>
class FloatStoredSincReader {
    template<class,std::size_t,std::size_t,std::size_t>
    friend class PreparedFloatDeltaSincReader;
    static_assert(std::is_same_v<T,double>, "FloatStoredSincReader requires double output/design");
    using Legacy = WindowedSincReader<T,Taps,Phases>;
    static_assert(PreparedPhases>0 && PreparedPhases<=Phases && Phases%PreparedPhases==0,
                  "Prepared phases must be an exact positive divisor of legacy phases");
    static constexpr double sampleLower = std::numeric_limits<float>::min();
    static constexpr double sampleUpper = static_cast<double>(std::numeric_limits<float>::max()) /
        (8. * static_cast<double>(Taps));
    static_assert(std::numeric_limits<float>::is_iec559 && sizeof(float)==4 &&
                  std::numeric_limits<double>::is_iec559 && sizeof(double)==8,
                  "IEEE binary32/binary64 required");
public:
    static constexpr std::size_t taps = Taps, phases = Phases;
    static constexpr std::size_t preparedPhases = PreparedPhases;
    static constexpr std::size_t coefficientBytes = (PreparedPhases+1)*Taps*sizeof(float);
    static constexpr std::size_t leftSupport = Legacy::leftSupport;
    static constexpr std::size_t rightSupport = Legacy::rightSupport;

    // Transactional; allocations, if any, remain legacy preparation semantics.
    bool prepare(double cutoff, SincPhaseInterpolation interpolation) noexcept {
        Legacy next;
        if (!next.prepare(cutoff, interpolation)) return false;
        decltype(coefficients_) narrowed{};
        return prepareWithBanks(next, narrowed, interpolation);
    }

    // Explicit setup-only alternative. Both this stage and nested legacy
    // design scratch use nothrow heap allocation, with complete rollback.
    bool prepareHeapStaged(double cutoff, SincPhaseInterpolation interpolation) noexcept {
        if (!std::isfinite(cutoff) || !(cutoff > 0. && cutoff <= 1.) ||
            (interpolation != SincPhaseInterpolation::nearest &&
             interpolation != SincPhaseInterpolation::linear)) return false;
        struct PreparationStage {
            Legacy next;
            decltype(coefficients_) narrowed;
        };
        std::unique_ptr<PreparationStage> staged{
            new (std::nothrow) PreparationStage{} };
        if (!staged || !staged->next.prepareHeapStaged(cutoff, interpolation)) return false;
        return prepareWithBanks(staged->next, staged->narrowed, interpolation);
    }

private:
    bool prepareWithBanks(const Legacy& next,
                          std::array<float, (PreparedPhases + 1) * Taps>& narrowed,
                          SincPhaseInterpolation interpolation) noexcept {
        bool eligible = true;
        for (std::size_t i=0; i<narrowed.size(); ++i) {
            // Select exact nested rows after the original full-bank double design
            // and normalization; no coefficient redesign or callback transcendentals.
            const auto row=i/Taps,tap=i%Taps;
            const double weight = next.coefficients_[(row*(Phases/PreparedPhases))*Taps+tap];
            if (!(std::abs(weight)<=1.)) eligible = false;
            narrowed[i] = static_cast<float>(weight);
            if (!std::isfinite(narrowed[i])) eligible = false;
        }
        legacy_ = next;
        coefficients_ = narrowed;
        // Smaller grids support only linear interpolation. Nearest retains the
        // original full-bank endpoint selection and arithmetic via complete fallback.
        mixedReady_ = eligible && (PreparedPhases==Phases || interpolation==SincPhaseInterpolation::linear);
        return true;
    }

public:
    template<SincMixedBackend Backend>
    static constexpr SincMixedBackend compiledBackend() noexcept {
        static_assert(Backend==SincMixedBackend::portableFma || Backend==SincMixedBackend::neon4,
                      "Unsupported backend");
#if defined(__aarch64__)
        return Backend;
#else
        return SincMixedBackend::portableFma;
#endif
    }

    // Deliberately expose legacy calls for a source-compatible local adapter.
    // These methods do not select mixed precision implicitly.
    bool readHistory(const DelayLine<T>& h, std::size_t c, double a, T& o) const noexcept {
        return legacy_.readHistory(h,c,a,o);
    }
    bool readPeriodic(const T* t, std::size_t n, double p, T& o) const noexcept {
        return legacy_.readPeriodic(t,n,p,o);
    }

    template<SincMixedPrecision Precision, SincMixedBackend Backend>
    bool readHistoryWithPolicy(const DelayLine<T>& history, std::size_t capacity,
                               double age, T& output) const noexcept {
        std::array<T,1> next;
        if (!readHistoriesWithPolicy<Precision,Backend,1>({&history},{capacity},age,next)) return false;
        output=next[0]; return true;
    }

    template<SincMixedPrecision Precision, SincMixedBackend Backend, std::size_t Channels>
    bool readHistoriesWithPolicy(const std::array<const DelayLine<T>*,Channels>& histories,
            const std::array<std::size_t,Channels>& capacities, double age,
            std::array<T,Channels>& output) const noexcept {
        validatePolicies<Precision,Backend>();
        static_assert(Channels>0, "At least one history required");
        for (auto* h:histories) if (!h) return false;
        const auto fallback = [&]() noexcept {
            std::array<T,Channels> next;
            for (std::size_t c=0;c<Channels;++c)
                if (!legacy_.readHistory(*histories[c],capacities[c],age,next[c])) return false;
            output=next; return true;
        };
        if (!mixedReady_) return fallback();
        if (!legacy_.ready_ || !std::isfinite(age) || age<0.) return false;
        const double base=std::floor(age);
        for (auto n:capacities)
            if (n<Taps+2 || static_cast<long double>(n)>std::ldexp(1.L,Legacy::historyDigits) ||
                base<static_cast<double>(leftSupport+1) ||
                base>static_cast<double>(n-2-rightSupport)) return false;
        const auto firstAge=static_cast<std::size_t>(base)-leftSupport;
        std::array<HistoryCursor,Channels> cursors;
        for (std::size_t c=0;c<Channels;++c) {
            if (capacities[c]!=histories[c]->capacity() ||
                !histories[c]->rawIntegralWindow(firstAge,Taps,cursors[c].window) ||
                !std::isfinite(histories[c]->read(static_cast<T>(firstAge))) ||
                !cursors[c].start()) return fallback();
        }
        std::size_t phase=0; double mix=0.;
        selectPreparedPhase(age-base,phase,mix);
        if (!convolve<Backend>(cursors,phase,static_cast<float>(mix),output)) return fallback();
        return true;
    }

    template<SincMixedPrecision Precision, SincMixedBackend Backend>
    bool readPeriodicWithPolicy(const T* table, std::size_t size, double position,
                                T& output) const noexcept {
        validatePolicies<Precision,Backend>();
        const auto fallback=[&]() noexcept { return legacy_.readPeriodic(table,size,position,output); };
        if (!mixedReady_) return fallback();
        if (!legacy_.ready_ || !table || size==0 || !std::isfinite(position) ||
            static_cast<long double>(size)>std::ldexp(1.L,53)) return false;
        double wrapped=std::fmod(position,static_cast<double>(size));
        if (wrapped<0.) wrapped+=static_cast<double>(size);
        if (wrapped>=static_cast<double>(size)) wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0; double mix=0.; selectPreparedPhase(wrapped-base,phase,mix);
        const std::size_t integer=static_cast<std::size_t>(base), left=leftSupport%size;
        const auto index=integer>=left? integer-left : size-(left-integer);
        std::array<PeriodicCursor,1> cursors{{{table,size,index}}};
        std::array<T,1> next;
        if (!convolve<Backend>(cursors,phase,static_cast<float>(mix),next)) return fallback();
        output=next[0]; return true;
    }

    // Explicit float-storage overloads. All geometry and fallback arithmetic
    // remain double; fallback uses the already-stored rounded samples, never
    // claims to reconstruct discarded double source bits.
    bool readHistory(const DelayLine<float>& history,std::size_t capacity,
                     double age,T& output) const noexcept {
        if(!validFloatGeometry(history,capacity,age))return false;
        const double base=std::floor(age);
        std::size_t phase=0;double mix=0.;legacy_.selectPhase(age-base,phase,mix);
        double value=0.;
        for(std::size_t tap=0;tap<Taps;++tap){
            const double sample=history.template readWithArithmetic<double>(
                base-double(leftSupport)+double(tap));
            if(!std::isfinite(sample))return false;
            value+=legacy_.coefficient(phase,tap,mix)*sample;
        }
        return Legacy::assign(value,output);
    }
    bool readPeriodic(const float* table,std::size_t size,double position,T& output) const noexcept {
        if(!legacy_.ready_ || !table || size==0 || !std::isfinite(position) ||
            static_cast<long double>(size)>std::ldexp(1.L,53))return false;
        double wrapped=std::fmod(position,double(size));
        if(wrapped<0.)wrapped+=double(size);
        if(wrapped>=double(size))wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0;double mix=0.;legacy_.selectPhase(wrapped-base,phase,mix);
        const auto integer=std::size_t(base),left=leftSupport%size;
        auto index=integer>=left?integer-left:size-(left-integer);
        double value=0.;
        for(std::size_t tap=0;tap<Taps;++tap){
            const double sample=static_cast<double>(table[index]);
            if(!std::isfinite(sample))return false;
            value+=legacy_.coefficient(phase,tap,mix)*sample;
            if(++index==size)index=0;
        }
        return Legacy::assign(value,output);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readHistoryWithPolicy(const DelayLine<float>& history,std::size_t capacity,
                               double age,T& output) const noexcept {
        std::array<T,1> next;
        if(!readHistoriesWithPolicy<Precision,Backend,1>({&history},{capacity},age,next))return false;
        output=next[0];return true;
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels>
    bool readHistoriesWithPolicy(const std::array<const DelayLine<float>*,Channels>& histories,
            const std::array<std::size_t,Channels>& capacities,double age,
            std::array<T,Channels>& output) const noexcept {
        validatePolicies<Precision,Backend>();static_assert(Channels>0,"At least one history required");
        for(auto* history:histories)if(!history)return false;
        const auto fallback=[&]() noexcept {
            std::array<T,Channels> next;
            for(std::size_t c=0;c<Channels;++c)
                if(!readHistory(*histories[c],capacities[c],age,next[c]))return false;
            output=next;return true;
        };
        for(std::size_t c=0;c<Channels;++c)
            if(!validFloatGeometry(*histories[c],capacities[c],age))return false;
        if(!mixedReady_)return fallback();
        const double base=std::floor(age);
        const auto firstAge=std::size_t(base)-leftSupport;
        std::array<FloatHistoryCursor,Channels> cursors;
        for(std::size_t c=0;c<Channels;++c){
            if(capacities[c]!=histories[c]->capacity() ||
                !histories[c]->rawIntegralWindow(firstAge,Taps,cursors[c].window) ||
                !std::isfinite(histories[c]->template readWithArithmetic<double>(double(firstAge))) ||
                !cursors[c].start())return fallback();
        }
        std::size_t phase=0;double mix=0.;selectPreparedPhase(age-base,phase,mix);
        if(!convolve<Backend>(cursors,phase,float(mix),output))return fallback();
        return true;
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readPeriodicWithPolicy(const float* table,std::size_t size,double position,T& output) const noexcept {
        validatePolicies<Precision,Backend>();
        const auto fallback=[&]() noexcept{return readPeriodic(table,size,position,output);};
        if(!mixedReady_)return fallback();
        if(!legacy_.ready_ || !table || size==0 || !std::isfinite(position) ||
            static_cast<long double>(size)>std::ldexp(1.L,53))return false;
        double wrapped=std::fmod(position,double(size));
        if(wrapped<0.)wrapped+=double(size);
        if(wrapped>=double(size))wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0;double mix=0.;selectPreparedPhase(wrapped-base,phase,mix);
        const auto integer=std::size_t(base),left=leftSupport%size;
        const auto index=integer>=left?integer-left:size-(left-integer);
        std::array<FloatPeriodicCursor,1> cursors{{{table,size,index}}};std::array<T,1> next;
        if(!convolve<Backend>(cursors,phase,float(mix),next))return fallback();
        output=next[0];return true;
    }


    // Optional producer-certified periodic batch. A failed batch preserves all
    // outputs. Ineligible tables/cancellation retain the original independently
    // checked mixed policy for EACH channel, including mixed-vs-double routing.
    template<SincMixedPrecision Precision,SincMixedBackend Backend,
             std::size_t Channels,std::size_t Capacity,class Epoch>
    bool readCertifiedFloatPeriodicsWithPolicy(
            const std::array<const CertifiedFloatPeriodicTable<Capacity,Epoch>*,Channels>& tables,
            double position,std::array<T,Channels>& output)const noexcept{
        return withCoordinatePolicies<SincGeometryPolicy::legacyLongDouble,
            SincPeriodicWrapPolicy::legacyFmod>().template
            readCertifiedFloatPeriodicsWithPolicy<Precision,Backend,Channels>(tables,position,output);
    }

    // Optional write-certified FLOAT history. Owns no samples, cache or token;
    // a scoped const borrow protects the sole CertifiedDelayHistory storage.
    // Unsafe/wide-domain histories use the original checked mixed policy.
    template<SincMixedPrecision Precision,SincMixedBackend Backend,class Epoch>
    bool readCertifiedFloatHistoryWithPolicy(const CertifiedDelayHistory<float,Epoch>& history,
                                             double age,T& output) const noexcept {
        std::array<T,1> next;
        if(!readCertifiedFloatHistoriesWithPolicy<Precision,Backend,1>(
                std::array<const CertifiedDelayHistory<float,Epoch>*,1>{&history},age,next))return false;
        output=next[0];return true;
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels,class Epoch>
    bool readCertifiedFloatHistoriesWithPolicy(
            const std::array<const CertifiedDelayHistory<float,Epoch>*,Channels>& histories,
            double age,std::array<T,Channels>& output) const noexcept {
        validatePolicies<Precision,Backend>();static_assert(Channels>0,"At least one history required");
        static_assert(Taps<=1048576,"Certified float proof covers at most2^20 taps");
        for(const auto* h:histories)if(!h)return false;
        if(!legacy_.ready_ || !std::isfinite(age) || age<0.)return false;
        using History=CertifiedDelayHistory<float,Epoch>;
        std::array<typename History::ReadBorrow,Channels> borrows;
        std::array<const DelayLine<float>*,Channels> raw{};
        std::array<std::size_t,Channels> capacities{};
        bool certified=mixedReady_;
        for(std::size_t c=0;c<Channels;++c){
            if(!histories[c]->borrow(borrows[c]))return false;
            raw[c]=borrows[c].underlying();capacities[c]=borrows[c].capacity();
            if(!raw[c] || !validFloatGeometry(*raw[c],capacities[c],age))return false;
            // Prepared weights have magnitude<=1 before rounding. Their
            // interpolation and <=2^20 terms leave a conservative8x margin.
            certified=certified && borrows[c].certified() &&
                double(borrows[c].maximumMagnitude())<=sampleUpper;
        }
        const auto fallback=[&]()noexcept{
            return readHistoriesWithPolicy<Precision,Backend,Channels>(raw,capacities,age,output);
        };
        if(!certified)return fallback();
        const double base=std::floor(age);
        const auto firstAge=std::size_t(base)-leftSupport;
        std::array<CertifiedFloatHistoryCursor<Epoch>,Channels> cursors;
        for(std::size_t c=0;c<Channels;++c)
            if(!borrows[c].rawIntegralWindow(firstAge,Taps,cursors[c].window) ||
                !cursors[c].start())return fallback();
        std::size_t phase=0;double mix=0.;selectPreparedPhase(age-base,phase,mix);
        // Only this explicit call removes classification. Final zero/subnormal
        // or exceptional results still restart the complete checked policy.
        if(!convolve<Backend,true>(cursors,phase,float(mix),output))return fallback();
        return true;
    }

    // Setup-only exact export of the retained full double bank, independent of
    // the float prepared grid. Failure preserves output; no bank is redesigned.
    bool exportLinearCoefficientBank(std::array<double,(Phases+1)*Taps>& output) const noexcept {
        return legacy_.exportLinearCoefficientBank(output);
    }

    // Nonowning serial-access view. It must not outlive this reader, and each
    // successful prepare changes the configuration observed by existing views.
    // No extra coefficient/sample owner, allocation, cache or FP mode mutation.
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap>
    class CoordinatePolicyView;
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap,bool PreparedDeltas>
    class CoefficientPolicyView : private detail::SincFloatDeltaViewStorage<PreparedDeltas,
            detail::SincPreparedFloatDeltaBank<Taps,PreparedPhases>> {
        using DeltaBank=detail::SincPreparedFloatDeltaBank<Taps,PreparedPhases>;
        using DeltaStorage=detail::SincFloatDeltaViewStorage<PreparedDeltas,DeltaBank>;
        friend class PreparedFloatDeltaSincReader<T,Taps,Phases,PreparedPhases>;
        template<SincGeometryPolicy,SincPeriodicWrapPolicy> friend class CoordinatePolicyView;
        static_assert(Geometry==SincGeometryPolicy::legacyLongDouble ||
                      Geometry==SincGeometryPolicy::exactIntegerWhenAvailable,"Unsupported geometry policy");
        static_assert(Wrap==SincPeriodicWrapPolicy::legacyFmod ||
                      Wrap==SincPeriodicWrapPolicy::skipWrappedNormal,"Unsupported wrap policy");
        friend class FloatStoredSincReader;
        explicit CoefficientPolicyView(const FloatStoredSincReader& owner) noexcept:owner_(owner){
            static_assert(!PreparedDeltas,"Prepared view requires its owned delta bank");
        }
        CoefficientPolicyView(const FloatStoredSincReader& owner,const DeltaBank& bank) noexcept
            :DeltaStorage(bank),owner_(owner){
            static_assert(PreparedDeltas,"Ordinary view has no delta bank");
        }
    public:
        template<SincMixedBackend Backend>
        static constexpr SincMixedBackend compiledBackend() noexcept {
            return FloatStoredSincReader::template compiledBackend<Backend>();
        }
    // Deliberately expose legacy calls for a source-compatible local adapter.
    // These methods do not select mixed precision implicitly.
    bool readHistory(const DelayLine<T>& h, std::size_t c, double a, T& o) const noexcept {
        return owner_.legacy_.readHistory(h,c,a,o);
    }
    bool readPeriodic(const T* t, std::size_t n, double p, T& o) const noexcept {
        if(!owner_.legacy_.ready_ || !t || n==0 || !std::isfinite(p) ||
            (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable && detail::sincHasExactSizeLongDouble ? detail::sincIntegerSizeExceedsBinaryPower<53>(n) : static_cast<long double>(n)>std::ldexp(1.L,53)))return false;
        double wrapped=(Wrap==SincPeriodicWrapPolicy::skipWrappedNormal && periodicCoordinateAlreadyWrapped(p,double(n)) ? p : std::fmod(p,double(n)));
        if(wrapped<0.)wrapped+=double(n);
        if(wrapped>=double(n))wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0;double mix=0.;owner_.legacy_.selectPhase(wrapped-base,phase,mix);
        const auto integer=std::size_t(base),left=leftSupport%n;
        auto index=integer>=left?integer-left:n-(left-integer);
        double value=0.;
        for(std::size_t tap=0;tap<Taps;++tap){
            const T sample=t[index];if(!std::isfinite(sample))return false;
            value+=owner_.legacy_.coefficient(phase,tap,mix)*static_cast<double>(sample);
            if(++index==n)index=0;
        }
        return Legacy::assign(value,o);
    }

    template<SincMixedPrecision Precision, SincMixedBackend Backend>
    bool readHistoryWithPolicy(const DelayLine<T>& history, std::size_t capacity,
                               double age, T& output) const noexcept {
        std::array<T,1> next;
        if (!readHistoriesWithPolicy<Precision,Backend,1>({&history},{capacity},age,next)) return false;
        output=next[0]; return true;
    }

    template<SincMixedPrecision Precision, SincMixedBackend Backend, std::size_t Channels>
    bool readHistoriesWithPolicy(const std::array<const DelayLine<T>*,Channels>& histories,
            const std::array<std::size_t,Channels>& capacities, double age,
            std::array<T,Channels>& output) const noexcept {
        validatePolicies<Precision,Backend>();
        static_assert(Channels>0, "At least one history required");
        for (auto* h:histories) if (!h) return false;
        const auto fallback = [&]() noexcept {
            std::array<T,Channels> next;
            for (std::size_t c=0;c<Channels;++c)
                if (!owner_.legacy_.readHistory(*histories[c],capacities[c],age,next[c])) return false;
            output=next; return true;
        };
        if (!owner_.mixedReady_) return fallback();
        if (!owner_.legacy_.ready_ || !std::isfinite(age) || age<0.) return false;
        const double base=std::floor(age);
        for (auto n:capacities)
            if (n<Taps+2 || (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable && detail::sincHasExactSizeLongDouble ? detail::sincIntegerSizeExceedsBinaryPower<Legacy::historyDigits>(n) : static_cast<long double>(n)>std::ldexp(1.L,Legacy::historyDigits)) ||
                base<static_cast<double>(leftSupport+1) ||
                base>static_cast<double>(n-2-rightSupport)) return false;
        const auto firstAge=static_cast<std::size_t>(base)-leftSupport;
        std::array<HistoryCursor,Channels> cursors;
        for (std::size_t c=0;c<Channels;++c) {
            if (capacities[c]!=histories[c]->capacity() ||
                !histories[c]->rawIntegralWindow(firstAge,Taps,cursors[c].window) ||
                !std::isfinite(histories[c]->read(static_cast<T>(firstAge))) ||
                !cursors[c].start()) return fallback();
        }
        std::size_t phase=0; double mix=0.;
        owner_.selectPreparedPhase(age-base,phase,mix);
        if (!convolve<Backend>(cursors,phase,static_cast<float>(mix),output)) return fallback();
        return true;
    }

    template<SincMixedPrecision Precision, SincMixedBackend Backend>
    bool readPeriodicWithPolicy(const T* table, std::size_t size, double position,
                                T& output) const noexcept {
        validatePolicies<Precision,Backend>();
        const auto fallback=[&]() noexcept { return readPeriodic(table,size,position,output); };
        if (!owner_.mixedReady_) return fallback();
        if (!owner_.legacy_.ready_ || !table || size==0 || !std::isfinite(position) ||
            (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable && detail::sincHasExactSizeLongDouble ? detail::sincIntegerSizeExceedsBinaryPower<53>(size) : static_cast<long double>(size)>std::ldexp(1.L,53))) return false;
        double wrapped=(Wrap==SincPeriodicWrapPolicy::skipWrappedNormal && periodicCoordinateAlreadyWrapped(position,static_cast<double>(size)) ? position : std::fmod(position,static_cast<double>(size)));
        if (wrapped<0.) wrapped+=static_cast<double>(size);
        if (wrapped>=static_cast<double>(size)) wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0; double mix=0.; owner_.selectPreparedPhase(wrapped-base,phase,mix);
        const std::size_t integer=static_cast<std::size_t>(base), left=leftSupport%size;
        const auto index=integer>=left? integer-left : size-(left-integer);
        std::array<PeriodicCursor,1> cursors{{{table,size,index}}};
        std::array<T,1> next;
        if (!convolve<Backend>(cursors,phase,static_cast<float>(mix),next)) return fallback();
        output=next[0]; return true;
    }

    // Explicit float-storage overloads. All geometry and fallback arithmetic
    // remain double; fallback uses the already-stored rounded samples, never
    // claims to reconstruct discarded double source bits.
    bool readHistory(const DelayLine<float>& history,std::size_t capacity,
                     double age,T& output) const noexcept {
        if(!validFloatGeometry(history,capacity,age))return false;
        const double base=std::floor(age);
        std::size_t phase=0;double mix=0.;owner_.legacy_.selectPhase(age-base,phase,mix);
        double value=0.;
        for(std::size_t tap=0;tap<Taps;++tap){
            const double sample=history.template readWithArithmetic<double>(
                base-double(leftSupport)+double(tap));
            if(!std::isfinite(sample))return false;
            value+=owner_.legacy_.coefficient(phase,tap,mix)*sample;
        }
        return Legacy::assign(value,output);
    }
    bool readPeriodic(const float* table,std::size_t size,double position,T& output) const noexcept {
        if(!owner_.legacy_.ready_ || !table || size==0 || !std::isfinite(position) ||
            (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable && detail::sincHasExactSizeLongDouble ? detail::sincIntegerSizeExceedsBinaryPower<53>(size) : static_cast<long double>(size)>std::ldexp(1.L,53)))return false;
        double wrapped=(Wrap==SincPeriodicWrapPolicy::skipWrappedNormal && periodicCoordinateAlreadyWrapped(position,double(size)) ? position : std::fmod(position,double(size)));
        if(wrapped<0.)wrapped+=double(size);
        if(wrapped>=double(size))wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0;double mix=0.;owner_.legacy_.selectPhase(wrapped-base,phase,mix);
        const auto integer=std::size_t(base),left=leftSupport%size;
        auto index=integer>=left?integer-left:size-(left-integer);
        double value=0.;
        for(std::size_t tap=0;tap<Taps;++tap){
            const double sample=static_cast<double>(table[index]);
            if(!std::isfinite(sample))return false;
            value+=owner_.legacy_.coefficient(phase,tap,mix)*sample;
            if(++index==size)index=0;
        }
        return Legacy::assign(value,output);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readHistoryWithPolicy(const DelayLine<float>& history,std::size_t capacity,
                               double age,T& output) const noexcept {
        std::array<T,1> next;
        if(!readHistoriesWithPolicy<Precision,Backend,1>({&history},{capacity},age,next))return false;
        output=next[0];return true;
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels>
    bool readHistoriesWithPolicy(const std::array<const DelayLine<float>*,Channels>& histories,
            const std::array<std::size_t,Channels>& capacities,double age,
            std::array<T,Channels>& output) const noexcept {
        validatePolicies<Precision,Backend>();static_assert(Channels>0,"At least one history required");
        for(auto* history:histories)if(!history)return false;
        const auto fallback=[&]() noexcept {
            std::array<T,Channels> next;
            for(std::size_t c=0;c<Channels;++c)
                if(!readHistory(*histories[c],capacities[c],age,next[c]))return false;
            output=next;return true;
        };
        for(std::size_t c=0;c<Channels;++c)
            if(!validFloatGeometry(*histories[c],capacities[c],age))return false;
        if(!owner_.mixedReady_)return fallback();
        const double base=std::floor(age);
        const auto firstAge=std::size_t(base)-leftSupport;
        std::array<FloatHistoryCursor,Channels> cursors;
        for(std::size_t c=0;c<Channels;++c){
            if(capacities[c]!=histories[c]->capacity() ||
                !histories[c]->rawIntegralWindow(firstAge,Taps,cursors[c].window) ||
                !std::isfinite(histories[c]->template readWithArithmetic<double>(double(firstAge))) ||
                !cursors[c].start())return fallback();
        }
        std::size_t phase=0;double mix=0.;owner_.selectPreparedPhase(age-base,phase,mix);
        if(!convolve<Backend>(cursors,phase,float(mix),output))return fallback();
        return true;
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readPeriodicWithPolicy(const float* table,std::size_t size,double position,T& output) const noexcept {
        validatePolicies<Precision,Backend>();
        const auto fallback=[&]() noexcept{return readPeriodic(table,size,position,output);};
        if(!owner_.mixedReady_)return fallback();
        if(!owner_.legacy_.ready_ || !table || size==0 || !std::isfinite(position) ||
            (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable && detail::sincHasExactSizeLongDouble ? detail::sincIntegerSizeExceedsBinaryPower<53>(size) : static_cast<long double>(size)>std::ldexp(1.L,53)))return false;
        double wrapped=(Wrap==SincPeriodicWrapPolicy::skipWrappedNormal && periodicCoordinateAlreadyWrapped(position,double(size)) ? position : std::fmod(position,double(size)));
        if(wrapped<0.)wrapped+=double(size);
        if(wrapped>=double(size))wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0;double mix=0.;owner_.selectPreparedPhase(wrapped-base,phase,mix);
        const auto integer=std::size_t(base),left=leftSupport%size;
        const auto index=integer>=left?integer-left:size-(left-integer);
        std::array<FloatPeriodicCursor,1> cursors{{{table,size,index}}};std::array<T,1> next;
        if(!convolve<Backend>(cursors,phase,float(mix),next))return fallback();
        output=next[0];return true;
    }


    template<SincMixedPrecision Precision,SincMixedBackend Backend,
             std::size_t Channels,std::size_t Capacity,class Epoch>
    bool readCertifiedFloatPeriodicsWithPolicy(
            const std::array<const CertifiedFloatPeriodicTable<Capacity,Epoch>*,Channels>& tables,
            double position,std::array<T,Channels>& output)const noexcept{
        validatePolicies<Precision,Backend>();
        static_assert(Channels>0,"At least one periodic table required");
        using Table=CertifiedFloatPeriodicTable<Capacity,Epoch>;
        std::array<typename Table::ReadBorrow,Channels> borrows;
        std::array<const float*,Channels> raw{};
        std::size_t size=0;
        bool certified=owner_.mixedReady_;
        const float upper=static_cast<float>(sampleUpper);
        std::uint32_t high;std::memcpy(&high,&upper,sizeof(high));
        if(double(upper)>sampleUpper)--high;
        for(std::size_t c=0;c<Channels;++c){
            if(!tables[c])return false;
            borrows[c]=tables[c]->borrow();
            if(!borrows[c].valid())return false;
            if(c==0)size=borrows[c].size();
            else if(size!=borrows[c].size())return false;
            raw[c]=borrows[c].data();
            certified=certified&&borrows[c].nonzeroNormal()&&
                borrows[c].maximumMagnitudeBits()<=high;
        }
        const auto valid=[&]()noexcept{
            for(const auto& b:borrows)if(!b.valid())return false;
            return true;
        };
        const auto fallback=[&]()noexcept{
            if(!valid())return false;
            std::array<T,Channels> next;
            for(std::size_t c=0;c<Channels;++c)
                if(!readPeriodicWithPolicy<Precision,Backend>(raw[c],size,position,next[c]))return false;
            if(!valid())return false;
            output=next;return true;
        };
        if(!certified)return fallback();
        if(!owner_.legacy_.ready_||size==0||!std::isfinite(position)||
            (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable&&detail::sincHasExactSizeLongDouble?
                detail::sincIntegerSizeExceedsBinaryPower<53>(size):
                static_cast<long double>(size)>std::ldexp(1.L,53)))return false;
        double wrapped=(Wrap==SincPeriodicWrapPolicy::skipWrappedNormal&&
            periodicCoordinateAlreadyWrapped(position,double(size))?position:std::fmod(position,double(size)));
        if(wrapped<0.)wrapped+=double(size);
        if(wrapped>=double(size))wrapped=0.;
        const double base=std::floor(wrapped);
        std::size_t phase=0;double mix=0.;owner_.selectPreparedPhase(wrapped-base,phase,mix);
        const auto integer=std::size_t(base),left=leftSupport%size;
        const auto index=integer>=left?integer-left:size-(left-integer);
        std::array<FloatPeriodicCursor,Channels> cursors;
        for(std::size_t c=0;c<Channels;++c)cursors[c]={raw[c],size,index};
        std::array<T,Channels> next;
        if(!convolve<Backend,true>(cursors,phase,float(mix),next))return fallback();
        if(!valid())return false;
        output=next;return true;
    }

    // Optional write-certified FLOAT history. Owns no samples, cache or token;
    // a scoped const borrow protects the sole CertifiedDelayHistory storage.
    // Unsafe/wide-domain histories use the original checked mixed policy.
    template<SincMixedPrecision Precision,SincMixedBackend Backend,class Epoch>
    bool readCertifiedFloatHistoryWithPolicy(const CertifiedDelayHistory<float,Epoch>& history,
                                             double age,T& output) const noexcept {
        std::array<T,1> next;
        if(!readCertifiedFloatHistoriesWithPolicy<Precision,Backend,1>(
                std::array<const CertifiedDelayHistory<float,Epoch>*,1>{&history},age,next))return false;
        output=next[0];return true;
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels,class Epoch>
    bool readCertifiedFloatHistoriesWithPolicy(
            const std::array<const CertifiedDelayHistory<float,Epoch>*,Channels>& histories,
            double age,std::array<T,Channels>& output) const noexcept {
        validatePolicies<Precision,Backend>();static_assert(Channels>0,"At least one history required");
        static_assert(Taps<=1048576,"Certified float proof covers at most2^20 taps");
        for(const auto* h:histories)if(!h)return false;
        if(!owner_.legacy_.ready_ || !std::isfinite(age) || age<0.)return false;
        using History=CertifiedDelayHistory<float,Epoch>;
        std::array<typename History::ReadBorrow,Channels> borrows;
        std::array<const DelayLine<float>*,Channels> raw{};
        std::array<std::size_t,Channels> capacities{};
        bool certified=owner_.mixedReady_;
        for(std::size_t c=0;c<Channels;++c){
            if(!histories[c]->borrow(borrows[c]))return false;
            raw[c]=borrows[c].underlying();capacities[c]=borrows[c].capacity();
            if(!raw[c] || !validFloatGeometry(*raw[c],capacities[c],age))return false;
            // Prepared weights have magnitude<=1 before rounding. Their
            // interpolation and <=2^20 terms leave a conservative8x margin.
            certified=certified && borrows[c].certified() &&
                double(borrows[c].maximumMagnitude())<=sampleUpper;
        }
        const auto fallback=[&]()noexcept{
            return readHistoriesWithPolicy<Precision,Backend,Channels>(raw,capacities,age,output);
        };
        if(!certified)return fallback();
        const double base=std::floor(age);
        const auto firstAge=std::size_t(base)-leftSupport;
        std::array<CertifiedFloatHistoryCursor<Epoch>,Channels> cursors;
        for(std::size_t c=0;c<Channels;++c)
            if(!borrows[c].rawIntegralWindow(firstAge,Taps,cursors[c].window) ||
                !cursors[c].start())return fallback();
        std::size_t phase=0;double mix=0.;owner_.selectPreparedPhase(age-base,phase,mix);
        // Only this explicit call removes classification. Final zero/subnormal
        // or exceptional results still restart the complete checked policy.
        if(!convolve<Backend,true>(cursors,phase,float(mix),output))return fallback();
        return true;
    }

    private:
    bool validFloatGeometry(const DelayLine<float>&,std::size_t capacity,double age) const noexcept {
        if(!owner_.legacy_.ready_ || capacity<Taps+2 || !std::isfinite(age) || age<0. ||
            (Geometry==SincGeometryPolicy::exactIntegerWhenAvailable && detail::sincHasExactSizeLongDouble ? detail::sincIntegerSizeExceedsBinaryPower<24>(capacity) : static_cast<long double>(capacity)>std::ldexp(1.L,24)))return false;
        const double base=std::floor(age);
        return base>=double(leftSupport+1) && base<=double(capacity-2-rightSupport);
    }
        template<SincMixedBackend Backend,bool Certified=false,class Cursor,std::size_t Channels>
        bool convolve(std::array<Cursor,Channels>& cursors,std::size_t phase,float mix,
                      std::array<T,Channels>& output) const noexcept {
            if constexpr(PreparedDeltas)
                return owner_.template convolvePreparedDeltas<Backend,Certified>(
                    cursors,phase,mix,output,*this->bank_);
            else return owner_.template convolve<Backend,Certified>(cursors,phase,mix,output);
        }
        const FloatStoredSincReader& owner_;
    };
    // Retain the original two-parameter view and its declared public method types.
    // Private implementation reuse does not expose a new public base conversion.
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap>
    class CoordinatePolicyView : private CoefficientPolicyView<Geometry,Wrap,false> {
        using Base=CoefficientPolicyView<Geometry,Wrap,false>;
        friend class FloatStoredSincReader;
        explicit CoordinatePolicyView(const FloatStoredSincReader& owner) noexcept:Base(owner){}
    public:
        template<SincMixedBackend Backend>
        static constexpr SincMixedBackend compiledBackend() noexcept {
            return Base::template compiledBackend<Backend>();
        }
        bool readHistory(const DelayLine<T>& h, std::size_t c, double a, T& o) const noexcept {
            return Base::readHistory(h,c,a,o);
        }
        bool readPeriodic(const T* t, std::size_t n, double p, T& o) const noexcept {
            return Base::readPeriodic(t,n,p,o);
        }
        template<SincMixedPrecision Precision, SincMixedBackend Backend>
        bool readHistoryWithPolicy(const DelayLine<T>& history, std::size_t capacity,
                                   double age, T& output) const noexcept {
            return Base::template readHistoryWithPolicy<Precision,Backend>(history,capacity,age,output);
        }
        template<SincMixedPrecision Precision, SincMixedBackend Backend, std::size_t Channels>
        bool readHistoriesWithPolicy(const std::array<const DelayLine<T>*,Channels>& histories,
                const std::array<std::size_t,Channels>& capacities, double age,
                std::array<T,Channels>& output) const noexcept {
            return Base::template readHistoriesWithPolicy<Precision,Backend,Channels>(histories,capacities,age,output);
        }
        template<SincMixedPrecision Precision, SincMixedBackend Backend>
        bool readPeriodicWithPolicy(const T* table, std::size_t size, double position,
                                    T& output) const noexcept {
            return Base::template readPeriodicWithPolicy<Precision,Backend>(table,size,position,output);
        }
        bool readHistory(const DelayLine<float>& history,std::size_t capacity,
        double age,T& output) const noexcept {
            return Base::readHistory(history,capacity,age,output);
        }
        bool readPeriodic(const float* table,std::size_t size,double position,T& output) const noexcept {
            return Base::readPeriodic(table,size,position,output);
        }
        template<SincMixedPrecision Precision,SincMixedBackend Backend>
        bool readHistoryWithPolicy(const DelayLine<float>& history,std::size_t capacity,
                                   double age,T& output) const noexcept {
            return Base::template readHistoryWithPolicy<Precision,Backend>(history,capacity,age,output);
        }
        template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels>
        bool readHistoriesWithPolicy(const std::array<const DelayLine<float>*,Channels>& histories,
                const std::array<std::size_t,Channels>& capacities,double age,
                std::array<T,Channels>& output) const noexcept {
            return Base::template readHistoriesWithPolicy<Precision,Backend,Channels>(histories,capacities,age,output);
        }
        template<SincMixedPrecision Precision,SincMixedBackend Backend>
        bool readPeriodicWithPolicy(const float* table,std::size_t size,double position,T& output) const noexcept {
            return Base::template readPeriodicWithPolicy<Precision,Backend>(table,size,position,output);
        }
        template<SincMixedPrecision Precision,SincMixedBackend Backend,
                 std::size_t Channels,std::size_t Capacity,class Epoch>
        bool readCertifiedFloatPeriodicsWithPolicy(
                const std::array<const CertifiedFloatPeriodicTable<Capacity,Epoch>*,Channels>& tables,
                double position,std::array<T,Channels>& output)const noexcept {
            return Base::template readCertifiedFloatPeriodicsWithPolicy<Precision,Backend,Channels,Capacity,Epoch>(tables,position,output);
        }
        template<SincMixedPrecision Precision,SincMixedBackend Backend,class Epoch>
        bool readCertifiedFloatHistoryWithPolicy(const CertifiedDelayHistory<float,Epoch>& history,
                                                 double age,T& output) const noexcept {
            return Base::template readCertifiedFloatHistoryWithPolicy<Precision,Backend,Epoch>(history,age,output);
        }
        template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels,class Epoch>
        bool readCertifiedFloatHistoriesWithPolicy(
                const std::array<const CertifiedDelayHistory<float,Epoch>*,Channels>& histories,
                double age,std::array<T,Channels>& output) const noexcept {
            return Base::template readCertifiedFloatHistoriesWithPolicy<Precision,Backend,Channels,Epoch>(histories,age,output);
        }
    };
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap>
    CoordinatePolicyView<Geometry,Wrap> withCoordinatePolicies() const & noexcept {
        return CoordinatePolicyView<Geometry,Wrap>(*this);
    }
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap>
    CoordinatePolicyView<Geometry,Wrap> withCoordinatePolicies() const && = delete;

private:
    void selectPreparedPhase(double fraction,std::size_t& phase,double& mix)const noexcept {
        if constexpr(PreparedPhases==Phases) legacy_.selectPhase(fraction,phase,mix);
        else {
            const double scaled=fraction*double(PreparedPhases);
            phase=std::size_t(std::floor(scaled));
            mix=scaled-double(phase);
        }
    }
    bool validFloatGeometry(const DelayLine<float>&,std::size_t capacity,double age) const noexcept {
        if(!legacy_.ready_ || capacity<Taps+2 || !std::isfinite(age) || age<0. ||
            static_cast<long double>(capacity)>std::ldexp(1.L,24))return false;
        const double base=std::floor(age);
        return base>=double(leftSupport+1) && base<=double(capacity-2-rightSupport);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    static constexpr void validatePolicies() noexcept {
        static_assert(Precision==SincMixedPrecision::float32Fma,"Unsupported precision");
        static_assert(Backend==SincMixedBackend::portableFma || Backend==SincMixedBackend::neon4,
                      "Unsupported backend");
    }
    struct HistoryCursor {
        using storage_type=T;
        typename DelayLine<T>::RawIntegralWindow window;
        typename DelayLine<T>::ReverseSpan span;
        std::size_t remaining=0;
        static constexpr bool reverse=true;
        bool start() noexcept { if (!window.readNextSpan(span)) return false; remaining=span.size; return true; }
        std::size_t available() const noexcept { return remaining; }
        const T* pointer(std::size_t offset, std::size_t count) const noexcept {
            return span.data+remaining-offset-count;
        }
        bool consume(std::size_t n,bool more) noexcept {
            remaining-=n; return remaining!=0 || !more || start();
        }
    };
    struct PeriodicCursor {
        using storage_type=T;
        const T* table=nullptr; std::size_t size=0,index=0;
        static constexpr bool reverse=false;
        std::size_t available() const noexcept { return size-index; }
        const T* pointer(std::size_t offset, std::size_t) const noexcept { return table+index+offset; }
        bool consume(std::size_t n,bool) noexcept { index+=n; if(index==size) index=0; return true; }
    };
    struct FloatHistoryCursor {
        using storage_type=float;
        typename DelayLine<float>::RawIntegralWindow window;
        typename DelayLine<float>::ReverseSpan span;
        std::size_t remaining=0;static constexpr bool reverse=true;
        bool start() noexcept{if(!window.readNextSpan(span))return false;remaining=span.size;return true;}
        std::size_t available()const noexcept{return remaining;}
        const float* pointer(std::size_t offset,std::size_t count)const noexcept{
            return span.data+remaining-offset-count;
        }
        bool consume(std::size_t n,bool more)noexcept{
            remaining-=n;return remaining!=0 || !more || start();
        }
    };
    template<class Epoch>
    struct CertifiedFloatHistoryCursor {
        using storage_type=float;
        typename CertifiedDelayHistory<float,Epoch>::ReadBorrow::RawWindow window;
        typename DelayLine<float>::ReverseSpan span;
        std::size_t remaining=0;static constexpr bool reverse=true;
        bool start()noexcept{if(!window.readNextSpan(span))return false;remaining=span.size;return true;}
        std::size_t available()const noexcept{return remaining;}
        const float* pointer(std::size_t offset,std::size_t count)const noexcept{
            return span.data+remaining-offset-count;
        }
        bool consume(std::size_t n,bool more)noexcept{
            remaining-=n;return remaining!=0 || !more || start();
        }
    };
    struct FloatPeriodicCursor {
        using storage_type=float;
        const float* table=nullptr;std::size_t size=0,index=0;static constexpr bool reverse=false;
        std::size_t available()const noexcept{return size-index;}
        const float* pointer(std::size_t offset,std::size_t)const noexcept{return table+index+offset;}
        bool consume(std::size_t n,bool)noexcept{index+=n;if(index==size)index=0;return true;}
    };
    static bool safeSample(double x) noexcept {
        std::uint64_t bits,low,high;
        std::memcpy(&bits,&x,8); std::memcpy(&low,&sampleLower,8); std::memcpy(&high,&sampleUpper,8);
        bits&=0x7fffffffffffffffULL;
        return bits>=low && bits<=high;
    }
    float weight(std::size_t phase,std::size_t tap,float mix) const noexcept {
        const float first=coefficients_[phase*Taps+tap];
        return mix==0.f || phase==PreparedPhases?first:std::fma(mix,coefficients_[(phase+1)*Taps+tap]-first,first);
    }
#if defined(__aarch64__)
    static __attribute__((always_inline)) bool safePair(float64x2_t v) noexcept {
        std::uint64_t low,high;
        std::memcpy(&low,&sampleLower,8);std::memcpy(&high,&sampleUpper,8);
        auto bits=vandq_u64(vreinterpretq_u64_f64(v),vdupq_n_u64(0x7fffffffffffffffULL));
        auto mask=vandq_u64(vcgeq_u64(bits,vdupq_n_u64(low)),vcleq_u64(bits,vdupq_n_u64(high)));
        return vminvq_u32(vreinterpretq_u32_u64(mask))==0xffffffffU;
    }
    static __attribute__((always_inline)) bool safeFour(float32x4_t v)noexcept {
        const auto bits=vandq_u32(vreinterpretq_u32_f32(v),vdupq_n_u32(0x7fffffffU));
        // Round the eligibility threshold downward for every supported tap count.
        const float upper=static_cast<float>(sampleUpper);
        std::uint32_t high;std::memcpy(&high,&upper,sizeof(high));
        if(double(upper)>sampleUpper)--high;
        const auto mask=vandq_u32(vcgeq_u32(bits,vdupq_n_u32(0x00800000U)),
                                  vcleq_u32(bits,vdupq_n_u32(high)));
        return vminvq_u32(mask)==0xffffffffU;
    }
    __attribute__((always_inline)) float32x4_t weights4(std::size_t phase,std::size_t tap,float mix) const noexcept {
        auto first=vld1q_f32(coefficients_.data()+phase*Taps+tap);
        return mix==0.f || phase==PreparedPhases?first:vfmaq_n_f32(first,vsubq_f32(
            vld1q_f32(coefficients_.data()+(phase+1)*Taps+tap),first),mix);
    }
#endif
    template<SincMixedBackend Backend,bool Certified=false,class Cursor,std::size_t Channels>
    bool convolve(std::array<Cursor,Channels>& cursors,std::size_t phase,float mix,
                  std::array<T,Channels>& output) const noexcept {
        std::array<float,Channels> tails{};
#if defined(__aarch64__)
        std::array<float32x4_t,Channels> sums;
        if constexpr(Backend==SincMixedBackend::neon4)
            for(auto& s:sums)s=vdupq_n_f32(0.f);
#endif
        std::size_t tap=0;
        while(tap<Taps) {
            std::size_t chunk=Taps-tap;
            for(auto& cursor:cursors) chunk=std::min(chunk,cursor.available());
            if(chunk==0)return false;
            std::size_t offset=0;
#if defined(__aarch64__)
            if constexpr(Backend==SincMixedBackend::neon4) {
                for(;offset+4<=chunk;offset+=4) {
                    std::array<float32x4_t,Channels> samples;
                    for(std::size_t c=0;c<Channels;++c) {
                        const auto* ptr=cursors[c].pointer(offset,4);
                        if constexpr(std::is_same_v<typename Cursor::storage_type,float>){
                            auto packed=vld1q_f32(ptr);
                            if constexpr(!Certified)if(!safeFour(packed))return false;
                            if constexpr(Cursor::reverse){
                                packed=vrev64q_f32(packed);packed=vextq_f32(packed,packed,2);
                            }
                            samples[c]=packed;
                        }else{
                            auto lo=vld1q_f64(ptr),hi=vld1q_f64(ptr+2);
                            if constexpr(!Certified)if(!safePair(lo)||!safePair(hi))return false;
                            if constexpr(Cursor::reverse) {
                                samples[c]=vcombine_f32(vcvt_f32_f64(vextq_f64(hi,hi,1)),
                                                        vcvt_f32_f64(vextq_f64(lo,lo,1)));
                            } else samples[c]=vcombine_f32(vcvt_f32_f64(lo),vcvt_f32_f64(hi));
                        }
                    }
                    const auto weights=weights4(phase,tap+offset,mix);
                    for(std::size_t c=0;c<Channels;++c)sums[c]=vfmaq_f32(sums[c],weights,samples[c]);
                }
            }
#endif
            for(;offset<chunk;++offset) {
                const float w=weight(phase,tap+offset,mix);
                for(std::size_t c=0;c<Channels;++c) {
                    const double sample=*cursors[c].pointer(offset,1);
                    if constexpr(!Certified)if(!safeSample(sample))return false;
                    tails[c]=std::fma(w,static_cast<float>(sample),tails[c]);
                }
            }
            tap+=chunk;
            for(auto& cursor:cursors)if(!cursor.consume(chunk,tap<Taps))return false;
        }
        std::array<T,Channels> next;
        for(std::size_t c=0;c<Channels;++c) {
            float value=tails[c];
#if defined(__aarch64__)
            if constexpr(Backend==SincMixedBackend::neon4)value+=vaddvq_f32(sums[c]);
#endif
            // Complete legacy call handles zero/cancellation/subnormal/overflow.
            if(!std::isnormal(value))return false;
            next[c]=static_cast<T>(value);
        }
        output=next;return true;
    }
    float preparedWeight(std::size_t phase,std::size_t tap,float mix,
            const detail::SincPreparedFloatDeltaBank<Taps,PreparedPhases>& deltas) const noexcept {
        const float first=coefficients_[phase*Taps+tap];
        return mix==0.f || phase==PreparedPhases?first:
            std::fma(mix,deltas.values[phase*Taps+tap],first);
    }
#if defined(__aarch64__)
    __attribute__((always_inline)) float32x4_t preparedWeights4(std::size_t phase,std::size_t tap,float mix,
            const detail::SincPreparedFloatDeltaBank<Taps,PreparedPhases>& deltas) const noexcept {
        auto first=vld1q_f32(coefficients_.data()+phase*Taps+tap);
        return mix==0.f || phase==PreparedPhases?first:
            vfmaq_n_f32(first,vld1q_f32(deltas.values.data()+phase*Taps+tap),mix);
    }
#endif
    // Kept separate to preserve the ordinary convolution's numerical boundary.
    // Dispatch once per convolution; unsafe banks use the literal original path.
    template<SincMixedBackend Backend,bool Certified=false,class Cursor,std::size_t Channels>
    bool convolvePreparedDeltas(std::array<Cursor,Channels>& cursors,std::size_t phase,float mix,
                  std::array<T,Channels>& output,const detail::SincPreparedFloatDeltaBank<Taps,PreparedPhases>& deltas) const noexcept {
        if(!deltas.ready)return convolve<Backend,Certified>(cursors,phase,mix,output);
        std::array<float,Channels> tails{};
#if defined(__aarch64__)
        std::array<float32x4_t,Channels> sums;
        if constexpr(Backend==SincMixedBackend::neon4)
            for(auto& s:sums)s=vdupq_n_f32(0.f);
#endif
        std::size_t tap=0;
        while(tap<Taps) {
            std::size_t chunk=Taps-tap;
            for(auto& cursor:cursors) chunk=std::min(chunk,cursor.available());
            if(chunk==0)return false;
            std::size_t offset=0;
#if defined(__aarch64__)
            if constexpr(Backend==SincMixedBackend::neon4) {
                for(;offset+4<=chunk;offset+=4) {
                    std::array<float32x4_t,Channels> samples;
                    for(std::size_t c=0;c<Channels;++c) {
                        const auto* ptr=cursors[c].pointer(offset,4);
                        if constexpr(std::is_same_v<typename Cursor::storage_type,float>){
                            auto packed=vld1q_f32(ptr);
                            if constexpr(!Certified)if(!safeFour(packed))return false;
                            if constexpr(Cursor::reverse){
                                packed=vrev64q_f32(packed);packed=vextq_f32(packed,packed,2);
                            }
                            samples[c]=packed;
                        }else{
                            auto lo=vld1q_f64(ptr),hi=vld1q_f64(ptr+2);
                            if constexpr(!Certified)if(!safePair(lo)||!safePair(hi))return false;
                            if constexpr(Cursor::reverse) {
                                samples[c]=vcombine_f32(vcvt_f32_f64(vextq_f64(hi,hi,1)),
                                                        vcvt_f32_f64(vextq_f64(lo,lo,1)));
                            } else samples[c]=vcombine_f32(vcvt_f32_f64(lo),vcvt_f32_f64(hi));
                        }
                    }
                    const auto weights=preparedWeights4(phase,tap+offset,mix,deltas);
                    for(std::size_t c=0;c<Channels;++c)sums[c]=vfmaq_f32(sums[c],weights,samples[c]);
                }
            }
#endif
            for(;offset<chunk;++offset) {
                const float w=preparedWeight(phase,tap+offset,mix,deltas);
                for(std::size_t c=0;c<Channels;++c) {
                    const double sample=*cursors[c].pointer(offset,1);
                    if constexpr(!Certified)if(!safeSample(sample))return false;
                    tails[c]=std::fma(w,static_cast<float>(sample),tails[c]);
                }
            }
            tap+=chunk;
            for(auto& cursor:cursors)if(!cursor.consume(chunk,tap<Taps))return false;
        }
        std::array<T,Channels> next;
        for(std::size_t c=0;c<Channels;++c) {
            float value=tails[c];
#if defined(__aarch64__)
            if constexpr(Backend==SincMixedBackend::neon4)value+=vaddvq_f32(sums[c]);
#endif
            // Complete legacy call handles zero/cancellation/subnormal/overflow.
            if(!std::isnormal(value))return false;
            next[c]=static_cast<T>(value);
        }
        output=next;return true;
    }
    Legacy legacy_;
    std::array<float,(PreparedPhases+1)*Taps> coefficients_{};
    bool mixedReady_=false;
};


// Separate opt-in owner: the ordinary four-parameter reader type, layout, bank
// and original coefficient/convolution source remain unchanged. No self pointer
// is stored, so ordinary memberwise copying/moving keeps the banks consistent.
template<class T=double,std::size_t Taps=64,std::size_t Phases=1024,
         std::size_t PreparedPhases=Phases>
class PreparedFloatDeltaSincReader {
    using Reader=FloatStoredSincReader<T,Taps,Phases,PreparedPhases>;
    using DeltaBank=detail::SincPreparedFloatDeltaBank<Taps,PreparedPhases>;
public:
    static constexpr std::size_t taps=Taps,phases=Phases,preparedPhases=PreparedPhases;
    static constexpr std::size_t coefficientBytes=Reader::coefficientBytes;
    static constexpr std::size_t preparedDeltaBytes=PreparedPhases*Taps*sizeof(float);
    static constexpr std::size_t leftSupport=Reader::leftSupport,rightSupport=Reader::rightSupport;
    static constexpr bool preparedDeltasRequireRoundToNearest=true;

    // Setup only. Invalid policy/cutoff/interpolation leaves the entire owner
    // unchanged. Unsupported setup rounding mode or slope values retain the
    // ordinary checked float path, with its complete-call double fallback.
    bool prepare(double cutoff,SincPhaseInterpolation interpolation,SincFloatDeltaPolicy policy) noexcept {
        if(policy!=SincFloatDeltaPolicy::roundToNearestLifetime)return false;
        if(!reader_.prepare(cutoff,interpolation))return false;
        return prepareDeltas();
    }
    // Optional setup scratch policy; all prepared-delta lifetime/arithmetic
    // checks and existing owner layout remain the same as ordinary prepare.
    bool prepareHeapStaged(double cutoff,SincPhaseInterpolation interpolation,SincFloatDeltaPolicy policy) noexcept {
        if(policy!=SincFloatDeltaPolicy::roundToNearestLifetime)return false;
        if(!reader_.prepareHeapStaged(cutoff,interpolation))return false;
        return prepareDeltas();
    }
private:
    bool prepareDeltas() noexcept {
        deltas_.ready=false;
        if(!reader_.mixedReady_ || std::fegetround()!=FE_TONEAREST)return true;
        for(std::size_t row=0;row<PreparedPhases;++row)
            for(std::size_t tap=0;tap<Taps;++tap)
                if(!prepareFloatNormalOrZeroDelta(reader_.coefficients_[row*Taps+tap],
                        reader_.coefficients_[(row+1)*Taps+tap],deltas_.values[row*Taps+tap]))return true;
        deltas_.ready=true;return true;
    }
public:
    bool preparedFloatDeltasReady() const noexcept {return deltas_.ready;}
    template<SincMixedBackend Backend>
    static constexpr SincMixedBackend compiledBackend() noexcept {
        return Reader::template compiledBackend<Backend>();
    }
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap>
    auto withCoordinatePolicies() const & noexcept {
        return typename Reader::template CoefficientPolicyView<Geometry,Wrap,true>(reader_,deltas_);
    }
    template<SincGeometryPolicy Geometry,SincPeriodicWrapPolicy Wrap>
    auto withCoordinatePolicies() const && = delete;

    // Strict no-policy reads retain the ordinary direct entry points.
    bool readHistory(const DelayLine<T>& h,std::size_t n,double age,T& out)const noexcept {
        return reader_.readHistory(h,n,age,out);
    }
    bool readHistory(const DelayLine<float>& h,std::size_t n,double age,T& out)const noexcept {
        return reader_.readHistory(h,n,age,out);
    }
    bool readPeriodic(const T* table,std::size_t n,double position,T& out)const noexcept {
        return reader_.readPeriodic(table,n,position,out);
    }
    bool readPeriodic(const float* table,std::size_t n,double position,T& out)const noexcept {
        return reader_.readPeriodic(table,n,position,out);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readHistoryWithPolicy(const DelayLine<T>& h,std::size_t n,double age,T& out)const noexcept {
        return view().template readHistoryWithPolicy<Precision,Backend>(h,n,age,out);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readHistoryWithPolicy(const DelayLine<float>& h,std::size_t n,double age,T& out)const noexcept {
        return view().template readHistoryWithPolicy<Precision,Backend>(h,n,age,out);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels>
    bool readHistoriesWithPolicy(const std::array<const DelayLine<T>*,Channels>& histories,
            const std::array<std::size_t,Channels>& capacities,double age,
            std::array<T,Channels>& output)const noexcept {
        return view().template readHistoriesWithPolicy<Precision,Backend,Channels>(histories,capacities,age,output);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels>
    bool readHistoriesWithPolicy(const std::array<const DelayLine<float>*,Channels>& histories,
            const std::array<std::size_t,Channels>& capacities,double age,
            std::array<T,Channels>& output)const noexcept {
        return view().template readHistoriesWithPolicy<Precision,Backend,Channels>(histories,capacities,age,output);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readPeriodicWithPolicy(const T* table,std::size_t n,double position,T& out)const noexcept {
        return view().template readPeriodicWithPolicy<Precision,Backend>(table,n,position,out);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend>
    bool readPeriodicWithPolicy(const float* table,std::size_t n,double position,T& out)const noexcept {
        return view().template readPeriodicWithPolicy<Precision,Backend>(table,n,position,out);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,class Epoch>
    bool readCertifiedFloatHistoryWithPolicy(const CertifiedDelayHistory<float,Epoch>& history,
            double age,T& output)const noexcept {
        return view().template readCertifiedFloatHistoryWithPolicy<Precision,Backend>(history,age,output);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels,class Epoch>
    bool readCertifiedFloatHistoriesWithPolicy(
            const std::array<const CertifiedDelayHistory<float,Epoch>*,Channels>& histories,
            double age,std::array<T,Channels>& output)const noexcept {
        return view().template readCertifiedFloatHistoriesWithPolicy<Precision,Backend,Channels>(histories,age,output);
    }
    template<SincMixedPrecision Precision,SincMixedBackend Backend,std::size_t Channels,
             std::size_t Capacity,class Epoch>
    bool readCertifiedFloatPeriodicsWithPolicy(
            const std::array<const CertifiedFloatPeriodicTable<Capacity,Epoch>*,Channels>& tables,
            double position,std::array<T,Channels>& output)const noexcept {
        return view().template readCertifiedFloatPeriodicsWithPolicy<Precision,Backend,Channels>(tables,position,output);
    }
    bool exportLinearCoefficientBank(std::array<double,(Phases+1)*Taps>& output) const noexcept {
        return reader_.exportLinearCoefficientBank(output);
    }
private:
    auto view() const noexcept {
        return withCoordinatePolicies<SincGeometryPolicy::legacyLongDouble,SincPeriodicWrapPolicy::legacyFmod>();
    }
    Reader reader_;
    DeltaBank deltas_;
};
} // namespace dsp_lab::runtime
