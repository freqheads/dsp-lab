// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_certified_history.hpp>
#include <dsp_lab/runtime_resampling_float.hpp>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <vector>
#include <type_traits>
#if defined(__aarch64__)
#include <arm_neon.h>
#endif
namespace dsp_lab::runtime {
enum class CachedChebyshevPrecision { doubleFma, float32Fma };
enum class CachedChebyshevBackend { portableFma, neon };

namespace detail {
struct CachedPower9Access;
// Explicit alternate evaluation only: the caller supplies the SAME cached
// double-basis frame used by the ordinary Clenshaw reader. No history, fitting,
// cadence or storage is introduced here. This changes rounding deliberately.
// Actual cache callers have |x|<=1 and sum(abs(basis)) bounded by prepare().
template<std::size_t Degree,std::size_t Channels,CachedChebyshevBackend Backend>
bool tryPairedCachedChebyshevEvaluate(
        const std::array<std::array<double,Channels>,Degree+1>& a,double x,
        std::array<double,Channels>& output)noexcept{
    static_assert(Degree>=1&&Degree<=16&&Channels>0);
    if(!std::isfinite(x)||x < -1.||x > 1.)return false;
    const double q=2.*x,r=std::fma(q,q,-1.);
    std::array<double,Channels> next{},b1{},b2{};
#if defined(__aarch64__)
    if constexpr(Backend==CachedChebyshevBackend::neon&&Channels==2){
        auto p1=vdupq_n_f64(0.),p2=p1;
        std::size_t k=Degree;
        for(;k>1;k-=2){
            const auto ak=vld1q_f64(a[k].data());
            const auto e=vfmaq_n_f64(vld1q_f64(a[k-1].data()),ak,q);
            const auto upper=vsubq_f64(vfmaq_n_f64(ak,p1,q),p2);
            const auto lower=vfmaq_n_f64(vfmaq_n_f64(e,p1,r),p2,-q);
            p1=lower;p2=upper;
        }
        if(k==1){
            const auto p=vsubq_f64(vfmaq_n_f64(vld1q_f64(a[1].data()),p1,q),p2);
            p2=p1;p1=p;
        }
        vst1q_f64(next.data(),vsubq_f64(vfmaq_n_f64(vld1q_f64(a[0].data()),p1,x),p2));
    }else
#endif
    {
        std::size_t k=Degree;
        for(;k>1;k-=2)for(std::size_t c=0;c<Channels;++c){
            const double e=std::fma(q,a[k][c],a[k-1][c]);
            const double upper=std::fma(q,b1[c],a[k][c])-b2[c];
            const double lower=std::fma(-q,b2[c],std::fma(r,b1[c],e));
            b1[c]=lower;b2[c]=upper;
        }
        if(k==1)for(std::size_t c=0;c<Channels;++c){
            const double b=std::fma(q,b1[c],a[1][c])-b2[c];
            b2[c]=b1[c];b1[c]=b;
        }
        for(std::size_t c=0;c<Channels;++c)
            next[c]=std::fma(x,b1[c],a[0][c])-b2[c];
    }
    for(double value:next)if(!(value==0.||std::isnormal(value)))return false;
    output=next;return true;
}
} // namespace detail


// Setup-only projection of an EXISTING normalized linear-interpolated phase
// bank. This fits kernel coefficients, never signal data or measured errors.
// Coefficient ordering is c0 + sum(k=1..Degree) ck*T_k(2*fraction-1).
// No frequency-dependent cutoff or support change is made.
template<std::size_t Degree,std::size_t Taps=64,std::size_t Phases=1024,
         std::size_t ProjectionNodes=1024>
class ChebyshevSincBasisPlan {
    static_assert(Degree>=1 && Degree<=16 && ProjectionNodes>Degree);
public:
    static constexpr std::size_t degree=Degree,taps=Taps,phases=Phases;
    using Coefficients=std::array<std::array<double,Degree+1>,Taps>;
    bool prepare(const WindowedSincReader<double,Taps,Phases>& reference) noexcept {
        return prepareReference(reference);
    }
    template<std::size_t PreparedPhases>
    bool prepare(const FloatStoredSincReader<double,Taps,Phases,PreparedPhases>& reference) noexcept {
        return prepareReference(reference);
    }
    template<std::size_t PreparedPhases>
    bool prepare(const PreparedFloatDeltaSincReader<double,Taps,Phases,PreparedPhases>& reference) noexcept {
        return prepareReference(reference);
    }
    // Explicit setup-only alternatives: heap-stage the exported full bank.
    // Allocation/export/projection failure preserves the complete old plan.
    bool prepareHeapStaged(const WindowedSincReader<double,Taps,Phases>& reference) noexcept {
        return prepareReferenceHeapStaged(reference);
    }
    template<std::size_t PreparedPhases>
    bool prepareHeapStaged(const FloatStoredSincReader<double,Taps,Phases,PreparedPhases>& reference) noexcept {
        return prepareReferenceHeapStaged(reference);
    }
    template<std::size_t PreparedPhases>
    bool prepareHeapStaged(const PreparedFloatDeltaSincReader<double,Taps,Phases,PreparedPhases>& reference) noexcept {
        return prepareReferenceHeapStaged(reference);
    }
private:
    template<class Reference>
    bool prepareReference(const Reference& reference) noexcept {
        std::array<double,(Phases+1)*Taps> bank{};
        if(!reference.exportLinearCoefficientBank(bank))return false;
        return prepareBank(bank);
    }
    template<class Reference>
    bool prepareReferenceHeapStaged(const Reference& reference) noexcept {
        using Bank=std::array<double,(Phases+1)*Taps>;
        std::unique_ptr<Bank> bank{new (std::nothrow) Bank{}};
        if(!bank || !reference.exportLinearCoefficientBank(*bank))return false;
        return prepareBank(*bank);
    }
    bool prepareBank(const std::array<double,(Phases+1)*Taps>& bank) noexcept {
        Coefficients next{};
        constexpr double pi=3.141592653589793238462643383279502884;
        for(std::size_t j=0;j<ProjectionNodes;++j){
            const double theta=pi*(double(j)+.5)/double(ProjectionNodes);
            const double fraction=.5+.5*std::cos(theta);
            const double position=fraction*double(Phases);
            // Very large projection grids can round the first node to an
            // endpoint; refuse transactionally before any phase+1 indexing.
            if(!(position>=0. && position<double(Phases)))return false;
            const auto phase=std::size_t(std::floor(position));
            const double mix=position-double(phase);
            std::array<double,Degree+1> scale{};
            scale[0]=1./double(ProjectionNodes);
            for(std::size_t k=1;k<=Degree;++k)
                scale[k]=(2./double(ProjectionNodes))*std::cos(double(k)*theta);
            for(std::size_t tap=0;tap<Taps;++tap){
                const double a=bank[phase*Taps+tap];
                const double w=a+mix*(bank[(phase+1)*Taps+tap]-a);
                for(std::size_t k=0;k<=Degree;++k)next[tap][k]+=w*scale[k];
            }
        }
        double l1=0.;
        for(const auto& row:next)for(double c:row){
            if(!std::isfinite(c))return false;
            l1+=std::abs(c);
        }
        if(!(l1>0.)||!std::isfinite(l1))return false;
        coefficients_=next;l1_=l1;ready_=true;return true;
    }
public:
    // Setup-only copy of an already prepared projected FIR plan.
    // No projection, coefficient conversion or runtime arithmetic occurs.
    bool prepare(const ChebyshevSincBasisPlan& source) noexcept {
        if(!source.ready_)return false;
        *this=source;return true;
    }
    // A prepared-plan copy needs no bank export or heap scratch.
    bool prepareHeapStaged(const ChebyshevSincBasisPlan& source) noexcept {
        return prepare(source);
    }
    bool ready()const noexcept{return ready_;}
    double absoluteCoefficientSum()const noexcept{return l1_;}
    const Coefficients& coefficients()const noexcept{return coefficients_;}
    double coefficient(std::size_t tap,double fraction)const noexcept{
        const double x=2.*fraction-1.;double b1=0.,b2=0.;
        for(std::size_t k=Degree;k>0;--k){
            const double b=std::fma(2.*x,b1,coefficients_[tap][k])-b2;b2=b1;b1=b;
        }
        return std::fma(x,b1,coefficients_[tap][0])-b2;
    }
private:
    friend struct detail::CachedPower9Access;
    Coefficients coefficients_{};double l1_=0.;bool ready_=false;
};

// Derived-data cache; CertifiedDelayHistory<float> remains the ONLY raw sample
// owner. Call pushAfterWrite once after all channel writes succeed. Never push
// for a read. Ages match DelayLine: age1 is the newest written raw sample.
// Raw ages1..Taps give integer centre age(Taps/2), so query cache age is
// floor(rawAge)-(Taps/2-1), with the original fractional coordinate unchanged.
// No audio queue, coordinate shift or additional history support is introduced.
// prepare allocates and may throw; reset/push/tryRead do not allocate. Serialized
// use only. Every false tryRead preserves output; caller runs its full original
// reader immediately. Missing pushes, resets, changed owners/bounds/capacities,
// unsafe inputs, unsupported/stale support and nonnormal results all return false.
template<std::size_t Degree,CachedChebyshevPrecision Precision,CachedChebyshevBackend Backend,
         std::size_t Channels=2,std::size_t Taps=64,std::size_t Phases=1024,
         std::size_t ProjectionNodes=1024,class Epoch=std::uint64_t,class SessionEpoch=std::uint64_t>
class CachedChebyshevHistory {
    static_assert(Channels>0 && Taps>=4 && Taps%2==0);
    static_assert(Precision==CachedChebyshevPrecision::doubleFma ||
                  Precision==CachedChebyshevPrecision::float32Fma,"Unsupported precision");
    static_assert(Backend==CachedChebyshevBackend::portableFma ||
                  Backend==CachedChebyshevBackend::neon,"Unsupported backend");
    static_assert(std::is_integral_v<SessionEpoch> && std::is_unsigned_v<SessionEpoch> &&
                  !std::is_same_v<SessionEpoch,bool>,"Unsigned session epoch required");
    static constexpr bool Float32Basis=Precision==CachedChebyshevPrecision::float32Fma;
public:
    using History=CertifiedDelayHistory<float,Epoch>;
    using Histories=std::array<const History*,Channels>;
    using Values=std::array<double,Channels>;
    using BasisScalar=std::conditional_t<Float32Basis,float,double>;
    using BasisValues=std::array<BasisScalar,Channels>;
    using FloatCoefficients=std::array<std::array<std::array<float,4>,(Degree+2)/2>,Taps>;
    static constexpr bool float32Basis=Float32Basis;
    // Optional float32 arithmetic has an explicit normal-domain certificate.
    // Zero is allowed; other smaller raw values use the complete original reader.
    static constexpr float minimumFloatInputMagnitude=0x1p-40f;
    static constexpr float minimumFloatCoefficientMagnitude=0x1p-32f;
    using Plan=ChebyshevSincBasisPlan<Degree,Taps,Phases,ProjectionNodes>;
    static constexpr std::size_t leftSupport=Taps/2-1,rightSupport=Taps/2;
    CachedChebyshevHistory()=default;
    CachedChebyshevHistory(const CachedChebyshevHistory&)=delete;
    CachedChebyshevHistory& operator=(const CachedChebyshevHistory&)=delete;
    CachedChebyshevHistory(CachedChebyshevHistory&&)=delete;
    CachedChebyshevHistory& operator=(CachedChebyshevHistory&&)=delete;
    static constexpr CachedChebyshevBackend compiledBackend() noexcept {
#if defined(__aarch64__)
        if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2)return Backend;
        else return CachedChebyshevBackend::portableFma;
#else
        return CachedChebyshevBackend::portableFma;
#endif
    }
    template<class Reference>
    bool prepare(const Histories& histories,float maximumMagnitude,const Reference& reference){
        if(!std::isnormal(maximumMagnitude)||maximumMagnitude<=0.f)return false;
        for(auto* h:histories)if(!h||!h->prepared()||h->capacity()<Taps+2||
            h->maximumMagnitude()!=maximumMagnitude)return false;
        const auto capacity=histories[0]->capacity();
        for(auto* h:histories)if(h->capacity()!=capacity)return false;
        Plan nextPlan;if(!nextPlan.prepare(reference))return false;
        // Conservative finite bound for every double FIR and Clenshaw stage.
        const double bound=double(maximumMagnitude)*nextPlan.absoluteCoefficientSum();
        if(!std::isnormal(bound)||bound>std::numeric_limits<double>::max()/1024.)return false;
        std::conditional_t<Float32Basis,FloatCoefficients,std::array<float,0>> nextFloat{};
        if constexpr(Float32Basis){
            if(bound>double(std::numeric_limits<float>::max())/1024.)return false;
            for(std::size_t tap=0;tap<Taps;++tap)for(std::size_t k=0;k<=Degree;++k){
                const float c=float(nextPlan.coefficients()[tap][k]);
                if(!std::isfinite(c)||(c!=0.f&&std::abs(c)<minimumFloatCoefficientMagnitude))return false;
                nextFloat[tap][k/2][(k%2)*2]=c;
                nextFloat[tap][k/2][(k%2)*2+1]=c;
            }
        }
        std::vector<Frame> next(capacity);
        floatCoefficients_=nextFloat;
        plan_=nextPlan;frames_.swap(next);histories_=histories;bound_=maximumMagnitude;
        capacity_=capacity;prepared_=true;reset(histories);return true;
    }
    // The only added scratch allocation is the projected reference bank.
    // Existing cache-frame allocation/throw/transaction behavior is reused.
    template<class Reference>
    bool prepareHeapStaged(const Histories& histories,float maximumMagnitude,const Reference& reference){
        if(!std::isnormal(maximumMagnitude)||maximumMagnitude<=0.f)return false;
        for(auto* h:histories)if(!h||!h->prepared()||h->capacity()<Taps+2||
            h->maximumMagnitude()!=maximumMagnitude)return false;
        const auto capacity=histories[0]->capacity();
        for(auto* h:histories)if(h->capacity()!=capacity)return false;
        Plan projected;if(!projected.prepareHeapStaged(reference))return false;
        return prepare(histories,maximumMagnitude,projected);
    }
    bool reset(const Histories& histories)noexcept{
        if(!prepared_||!sameOwners(histories))return false;
        invalidateReadSessions();
        for(auto& f:frames_)f.valid=false;
        next_=0;
        for(std::size_t c=0;c<Channels;++c){lastEpoch_[c]=histories[c]->epoch();discontinuity_[c]=histories[c]->discontinuityEpoch();}
        return true;
    }
    bool pushAfterWrite(const Histories& histories)noexcept{
        if(!prepared_||!sameOwners(histories))return false;
        bool continuous=true,eligible=true;
        for(std::size_t c=0;c<Channels;++c){
            auto* h=histories[c];
            if(h->capacity()!=capacity_||h->maximumMagnitude()!=bound_)return false;
            continuous=continuous && h->discontinuityEpoch()==discontinuity_[c] &&
                lastEpoch_[c]!=std::numeric_limits<Epoch>::max() && h->epoch()==lastEpoch_[c]+1;
            eligible=eligible&&h->certified();
        }
        invalidateReadSessions();
        if(!continuous){for(auto& f:frames_)f.valid=false;next_=0;}
        Frame& target=frames_[next_];target.valid=false;
        for(std::size_t c=0;c<Channels;++c){lastEpoch_[c]=histories[c]->epoch();discontinuity_[c]=histories[c]->discontinuityEpoch();target.epoch[c]=lastEpoch_[c];}
        if(++next_==capacity_)next_=0;
        if(!eligible)return false;
        std::array<typename History::ReadBorrow,Channels> borrows;
        std::array<typename History::ReadBorrow::RawWindow,Channels> windows;
        std::array<typename DelayLine<float>::ReverseSpan,Channels> spans{};
        std::array<std::size_t,Channels> positions{};
        for(std::size_t c=0;c<Channels;++c)
            if(!histories[c]->borrow(borrows[c])||!borrows[c].certified()||
               !borrows[c].rawIntegralWindow(1,Taps,windows[c]))return false;
        std::array<BasisValues,Degree+1> sums{};
#if defined(__aarch64__)
        std::array<float64x2_t,Degree+1> packed;
        std::array<float32x4_t,(Degree+2)/2> packedFloat;
        if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2 && !Float32Basis)for(auto& p:packed)p=vdupq_n_f64(0.);
        if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2 && Float32Basis)for(auto& p:packedFloat)p=vdupq_n_f32(0.f);
#endif
        const auto& coefficients=plan_.coefficients();
        // Each borrowed window contains exactly Taps samples in at most two
        // reverse spans. Zip their common contiguous runs before the tap loop;
        // retain ascending tap/channel order and every original FP operation.
        // Borrows outlive all raw pointers and forbid history mutation here.
        std::size_t tap=0;
        while(tap<Taps){
            std::size_t spanTaps=Taps-tap;
            for(std::size_t c=0;c<Channels;++c){
                if(positions[c]==0){if(!windows[c].readNextSpan(spans[c]))return false;positions[c]=spans[c].size;}
                if(positions[c]<spanTaps)spanTaps=positions[c];
            }
            // A successful readNextSpan is nonempty. spanTaps is positive and
            // no larger than Taps-tap, so stop cannot overflow or exceed Taps.
            const std::size_t stop=tap+spanTaps;
            for(;tap<stop;++tap){
                Values samples{};
                for(std::size_t c=0;c<Channels;++c){
                    const float sample=spans[c].data[--positions[c]];
                    if constexpr(Float32Basis)
                        if(sample!=0.f&&std::abs(sample)<minimumFloatInputMagnitude)return false;
                    samples[c]=double(sample);
                }
    #if defined(__aarch64__)
                if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2 && Float32Basis){
                    const std::array<float,4> values{float(samples[0]),float(samples[1]),float(samples[0]),float(samples[1])};
                    const auto pair=vld1q_f32(values.data());
                    for(std::size_t g=0;g<(Degree+2)/2;++g)
                        packedFloat[g]=vfmaq_f32(packedFloat[g],pair,vld1q_f32(floatCoefficients_[tap][g].data()));
                }else if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2){
                    const auto pair=vld1q_f64(samples.data());
                    for(std::size_t k=0;k<=Degree;++k)packed[k]=vfmaq_n_f64(packed[k],pair,coefficients[tap][k]);
                }else
    #endif
                for(std::size_t k=0;k<=Degree;++k)for(std::size_t c=0;c<Channels;++c){
                    if constexpr(Float32Basis)
                        sums[k][c]=std::fma(floatCoefficients_[tap][k/2][(k%2)*2],float(samples[c]),sums[k][c]);
                    else sums[k][c]=std::fma(coefficients[tap][k],samples[c],sums[k][c]);
                }
            }
        }
#if defined(__aarch64__)
        if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2 && Float32Basis){
            for(std::size_t g=0;g<(Degree+2)/2;++g){
                std::array<float,4> values{};vst1q_f32(values.data(),packedFloat[g]);
                for(std::size_t lane=0;lane<4;++lane){
                    const auto k=g*2+lane/2;
                    if(k<=Degree)sums[k][lane%2]=values[lane];
                }
            }
        }else if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2)for(std::size_t k=0;k<=Degree;++k)vst1q_f64(sums[k].data(),packed[k]);
#endif
        for(const auto& row:sums)for(double value:row)if(!normalOrZero(value))return false;
        target.basis=sums;target.valid=true;return true;
    }
    bool tryRead(const Histories& histories,double age,Values& output)const noexcept{
        if(!prepared_||!sameOwners(histories)||!std::isfinite(age)||age<0.)return false;
        const double base=std::floor(age);
        if(base<double(leftSupport+1)||base>double(capacity_-2-rightSupport))return false;
        for(std::size_t c=0;c<Channels;++c)if(histories[c]->epoch()!=lastEpoch_[c]||
            histories[c]->discontinuityEpoch()!=discontinuity_[c]||!histories[c]->certified()||
            histories[c]->capacity()!=capacity_||histories[c]->maximumMagnitude()!=bound_)return false;
        const auto q=std::size_t(base)-leftSupport;
        const auto index=next_>=q?next_-q:capacity_-(q-next_);
        const auto& frame=frames_[index];if(!frame.valid)return false;
        for(std::size_t c=0;c<Channels;++c)
            if(lastEpoch_[c]<q-1||frame.epoch[c]!=lastEpoch_[c]-(q-1))return false;
        const double x=2.*(age-base)-1.;Values next{},b1{},b2{};
        [[maybe_unused]] const auto basis=[&](std::size_t k){Values v{};for(std::size_t c=0;c<Channels;++c)v[c]=double(frame.basis[k][c]);return v;};
#if defined(__aarch64__)
        if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2){
            auto p1=vdupq_n_f64(0.),p2=p1;
            for(std::size_t k=Degree;k>0;--k){
                const auto p=vsubq_f64(vfmaq_n_f64(vld1q_f64(basis(k).data()),p1,2.*x),p2);p2=p1;p1=p;
            }
            vst1q_f64(next.data(),vsubq_f64(vfmaq_n_f64(vld1q_f64(basis(0).data()),p1,x),p2));
        }else
#endif
        for(std::size_t c=0;c<Channels;++c){
            for(std::size_t k=Degree;k>0;--k){const double b=std::fma(2.*x,b1[c],frame.basis[k][c])-b2[c];b2[c]=b1[c];b1[c]=b;}
            next[c]=std::fma(x,b1[c],frame.basis[0][c])-b2[c];
        }
        for(double v:next)if(!normalOrZero(v))return false;
        output=next;return true;
    }
    // A serial, nonowning tentative-read scope. Results MUST remain private
    // until validate() succeeds. Destroying owners ends the borrow lifetime.
    class ReadSession {
    public:
        ReadSession()=default;
        explicit operator bool()const noexcept{return owner_&&owner_->sessionCurrent(token_);}
        bool validate()const noexcept{
            return owner_&&owner_->sessionCurrent(token_)&&owner_->sessionOwnersCurrent(histories_);
        }
        bool tryReadTentative(double age,Values& output)const noexcept{
            // The token check precedes access to live frame storage: a serial
            // reset/reprepare/push invalidates this scope without stale views.
            if(!owner_||!owner_->sessionCurrent(token_)||!std::isfinite(age)||age<0.)return false;
            const double base=std::floor(age);
            if(base<double(leftSupport+1)||base>double(owner_->capacity_-2-rightSupport))return false;
        const auto q=std::size_t(base)-leftSupport;
        const auto index=owner_->next_>=q?owner_->next_-q:owner_->capacity_-(q-owner_->next_);
        const auto& frame=owner_->frames_[index];if(!frame.valid)return false;
        for(std::size_t c=0;c<Channels;++c)
            if(owner_->lastEpoch_[c]<q-1||frame.epoch[c]!=owner_->lastEpoch_[c]-(q-1))return false;
        const double x=2.*(age-base)-1.;Values next{},b1{},b2{};
        [[maybe_unused]] const auto basis=[&](std::size_t k){Values v{};for(std::size_t c=0;c<Channels;++c)v[c]=double(frame.basis[k][c]);return v;};
#if defined(__aarch64__)
        if constexpr(Backend==CachedChebyshevBackend::neon && Channels==2){
            auto p1=vdupq_n_f64(0.),p2=p1;
            for(std::size_t k=Degree;k>0;--k){
                const auto p=vsubq_f64(vfmaq_n_f64(vld1q_f64(basis(k).data()),p1,2.*x),p2);p2=p1;p1=p;
            }
            vst1q_f64(next.data(),vsubq_f64(vfmaq_n_f64(vld1q_f64(basis(0).data()),p1,x),p2));
        }else
#endif
        for(std::size_t c=0;c<Channels;++c){
            for(std::size_t k=Degree;k>0;--k){const double b=std::fma(2.*x,b1[c],frame.basis[k][c])-b2[c];b2[c]=b1[c];b1[c]=b;}
            next[c]=std::fma(x,b1[c],frame.basis[0][c])-b2[c];
        }
        for(double v:next)if(!CachedChebyshevHistory::normalOrZero(v))return false;
        output=next;return true;
        }
    private:
        friend class CachedChebyshevHistory;
        friend struct detail::CachedPower9Access;
        ReadSession(const CachedChebyshevHistory* owner,const Histories& histories,SessionEpoch token)noexcept
            :owner_(owner),histories_(histories),token_(token){}
        const CachedChebyshevHistory* owner_=nullptr;
        Histories histories_{};SessionEpoch token_=0;
    };
    ReadSession beginReadSession(const Histories& histories)const & noexcept{
        if(sessionExhausted_||!sessionOwnersCurrent(histories))return {};
        return ReadSession(this,histories,sessionEpoch_);
    }
    ReadSession beginReadSession(const Histories&)const &&=delete;
    // Explicit double-basis alternate. This borrowed view retains the ordinary
    // ReadSession token/owner checks; its results are TENTATIVE until validate().
    // Destroying the cache or raw owners ends the lifetime. Serialized use only.
    // Creating/copying a view neither owns samples nor changes cache state.
    class PairedEvaluationView {
    public:
        PairedEvaluationView()=default;
        explicit operator bool()const noexcept{return owner_&&bool(session_);}
        bool validate()const noexcept{return owner_&&session_.validate();}
        bool tryReadTentative(double age,Values& output)const noexcept{
            if constexpr(Float32Basis)return false;
            else{
                // ReadSession's token check MUST precede live frame access.
                // Raw-only writes, like the ordinary session, require the
                // final validate() before any tentative output is published.
                if(!owner_||!session_||!std::isfinite(age)||age<0.)return false;
                const double base=std::floor(age);
                if(base<double(leftSupport+1)||base>double(owner_->capacity_-2-rightSupport))return false;
                const auto q=std::size_t(base)-leftSupport;
                const auto index=owner_->next_>=q?owner_->next_-q:owner_->capacity_-(q-owner_->next_);
                const auto& frame=owner_->frames_[index];if(!frame.valid)return false;
                for(std::size_t c=0;c<Channels;++c)
                    if(owner_->lastEpoch_[c]<q-1||frame.epoch[c]!=owner_->lastEpoch_[c]-(q-1))return false;
                const double x=2.*(age-base)-1.;
                return detail::tryPairedCachedChebyshevEvaluate<Degree,Channels,Backend>(frame.basis,x,output);
            }
        }
    private:
        friend class CachedChebyshevHistory;
        PairedEvaluationView(const CachedChebyshevHistory* owner,const ReadSession& session)noexcept
            :owner_(owner),session_(session){}
        const CachedChebyshevHistory* owner_=nullptr;
        ReadSession session_{};
    };
    PairedEvaluationView beginPairedEvaluationView(const Histories& histories)const & noexcept{
        if constexpr(Float32Basis)return {};
        else{
            const auto session=beginReadSession(histories);
            if(!session)return {};
            return PairedEvaluationView(this,session);
        }
    }
    PairedEvaluationView beginPairedEvaluationView(const Histories&)const &&=delete;

    std::size_t derivedBytes()const noexcept{return frames_.size()*sizeof(Frame);}
    const Plan& plan()const noexcept{return plan_;}
private:
    friend struct detail::CachedPower9Access;
    // Saturation disables only the optional session for this object's
    // remaining lifetime; no reset/prepare can revive an old token by wrapping.
    void invalidateReadSessions()noexcept{
        if(sessionExhausted_)return;
        if(sessionEpoch_==std::numeric_limits<SessionEpoch>::max())sessionExhausted_=true;
        else ++sessionEpoch_;
    }
    bool sessionCurrent(SessionEpoch token)const noexcept{
        return !sessionExhausted_&&sessionEpoch_==token;
    }
    bool sessionOwnersCurrent(const Histories& histories)const noexcept{
        if(!prepared_||!sameOwners(histories))return false;
        for(std::size_t c=0;c<Channels;++c)if(histories[c]->epoch()!=lastEpoch_[c]||
            histories[c]->discontinuityEpoch()!=discontinuity_[c]||!histories[c]->certified()||
            histories[c]->capacity()!=capacity_||histories[c]->maximumMagnitude()!=bound_)return false;
        return true;
    }
    struct Frame{std::array<BasisValues,Degree+1> basis{};std::array<Epoch,Channels> epoch{};bool valid=false;};
    static bool normalOrZero(double value)noexcept{return value==0.||std::isnormal(value);}
    bool sameOwners(const Histories& h)const noexcept{return h==histories_;}
    std::vector<Frame> frames_;Plan plan_;Histories histories_{};
    std::conditional_t<Float32Basis,FloatCoefficients,std::array<float,0>> floatCoefficients_{};
    std::array<Epoch,Channels> lastEpoch_{},discontinuity_{};
    SessionEpoch sessionEpoch_=0;
    std::size_t capacity_=0,next_=0;float bound_=0.f;bool prepared_=false,sessionExhausted_=false;
};
} // namespace dsp_lab::runtime
