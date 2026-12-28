// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_power9_fir.hpp>

namespace dsp_lab::runtime {
// Explicit, experimentally qualified arithmetic. No ordinary cache changes type.
enum class CachedPower9Evaluation { hornerFma, estrinFma };

namespace detail {
// A data-free bridge, friended by the existing cache and its plan/session.
// The owner, raw storage, frame publication and mutation tokens remain those
// of CachedChebyshevHistory. Only the prepared FIR coefficients/evaluator vary.
struct CachedPower9Access {
    template<class Cache,std::size_t Taps>
    static bool prepareProjected(Cache& cache,const typename Cache::Histories& histories,
                                 float bound,const PreparedPower9Fir<Taps>& converted){
        static_assert(!Cache::float32Basis,"Power9 requires double derived storage");
        if(!converted.ready())return false;
        const double l1=converted.summary().powerL1;
        if(!(l1>0.)||!std::isnormal(l1))return false;
        typename Cache::Plan projected;
        projected.coefficients_=converted.coefficients();
        projected.l1_=l1;projected.ready_=true;
        // This calls the original owner prepare body, including its bound,
        // allocation, transaction, reset and nonwrapping-token behavior.
        return cache.prepare(histories,bound,projected);
    }
    template<class Cache,class Evaluator>
    static bool tryRead(const Cache& owner,const typename Cache::Histories& histories,
                        double age,typename Cache::Values& output,const Evaluator& evaluator)noexcept{
        if(!owner.sessionOwnersCurrent(histories))return false;
        return evaluateCurrentFrame(owner,age,output,evaluator);
    }
    template<class Cache,class Evaluator>
    static bool tryReadTentative(const Cache& owner,const typename Cache::ReadSession& session,
                                 double age,typename Cache::Values& output,
                                 const Evaluator& evaluator)noexcept{
        // Verify BOTH origin and token before touching any live frame. This
        // still requires final whole-batch session.validate() after raw writes.
        if(session.owner_!=&owner||!owner.sessionCurrent(session.token_))return false;
        return evaluateCurrentFrame(owner,age,output,evaluator);
    }
private:
    static bool normalOrZero(double value)noexcept{
        std::uint64_t bits=0;std::memcpy(&bits,&value,sizeof(bits));
        const auto magnitude=bits&UINT64_C(0x7fffffffffffffff);
        const auto exponent=bits&UINT64_C(0x7ff0000000000000);
        return magnitude==0||(exponent!=0&&exponent!=UINT64_C(0x7ff0000000000000));
    }
    template<class Cache,class Evaluator>
    static bool evaluateCurrentFrame(const Cache& owner,double age,typename Cache::Values& output,
                                     const Evaluator& evaluator)noexcept{
        static_assert(noexcept(evaluator(owner.frames_[0].basis,0.)),"No-throw evaluator required");
        if(!std::isfinite(age)||age<0.)return false;
        const double base=std::floor(age);
        if(base<double(Cache::leftSupport+1)||base>double(owner.capacity_-2-Cache::rightSupport))return false;
        const auto q=std::size_t(base)-Cache::leftSupport;
        const auto index=owner.next_>=q?owner.next_-q:owner.capacity_-(q-owner.next_);
        const auto& frame=owner.frames_[index];if(!frame.valid)return false;
        for(std::size_t c=0;c<output.size();++c)
            if(owner.lastEpoch_[c]<q-1||frame.epoch[c]!=owner.lastEpoch_[c]-(q-1))return false;
        const double x=2.*(age-base)-1.;
        const auto next=evaluator(frame.basis,x);
        for(double value:next)if(!normalOrZero(value))return false;
        output=next;return true;
    }
};

template<CachedPower9Evaluation Evaluation,CachedChebyshevBackend Backend,std::size_t Taps>
struct Power9FrameEvaluator {
    using Kernel=PreparedPower9Fir<Taps>;
    typename Kernel::Pair operator()(const typename Kernel::Frame& frame,double x)const noexcept{
        if constexpr(Evaluation==CachedPower9Evaluation::estrinFma)return Kernel::estrin(frame,x);
        else if constexpr(Backend==CachedChebyshevBackend::neon)return Kernel::hornerNeon(frame,x);
        else return Kernel::horner(frame,x);
    }
};
} // namespace detail

// Separate explicit degree9/double/two-channel owner. The original cache is
// private: its ordinary Clenshaw interface cannot interpret these power terms.
// Raw samples remain solely in CertifiedDelayHistory<float,Epoch>.
// Serialized use; this owner and both histories must outlive every session.
// Setup projects an existing reference, converts coefficients ONCE, then copies
// them into the original cache plan. Push forms new power FIR terms directly.
template<CachedPower9Evaluation Evaluation,CachedChebyshevBackend Backend,
         std::size_t Taps=64,std::size_t Phases=1024,std::size_t ProjectionNodes=1024,
         class Epoch=std::uint64_t,class SessionEpoch=std::uint64_t>
class CachedPower9History {
    static_assert(Evaluation==CachedPower9Evaluation::hornerFma||
                  Evaluation==CachedPower9Evaluation::estrinFma,"Unsupported power evaluation");
    using Cache=CachedChebyshevHistory<9,CachedChebyshevPrecision::doubleFma,Backend,
                                     2,Taps,Phases,ProjectionNodes,Epoch,SessionEpoch>;
    using Kernel=detail::PreparedPower9Fir<Taps>;
    using Evaluator=detail::Power9FrameEvaluator<Evaluation,Backend,Taps>;
public:
    using History=typename Cache::History;
    using Histories=typename Cache::Histories;
    using Values=typename Cache::Values;
    using Coefficients=typename Kernel::Coefficients;
    using ConversionSummary=typename Kernel::ConversionSummary;
    static constexpr std::size_t leftSupport=Cache::leftSupport,rightSupport=Cache::rightSupport;
    CachedPower9History()=default;
    CachedPower9History(const CachedPower9History&)=delete;
    CachedPower9History& operator=(const CachedPower9History&)=delete;
    CachedPower9History(CachedPower9History&&)=delete;
    CachedPower9History& operator=(CachedPower9History&&)=delete;
    static constexpr CachedChebyshevBackend compiledBackend()noexcept{return Cache::compiledBackend();}
    static constexpr CachedChebyshevBackend compiledEvaluationBackend()noexcept{
        if constexpr(Evaluation==CachedPower9Evaluation::hornerFma)return Cache::compiledBackend();
        else return CachedChebyshevBackend::portableFma;
    }
    template<class Reference>
    bool prepare(const Histories& histories,float maximumMagnitude,const Reference& reference){
        typename Cache::Plan source;
        if(!source.prepare(reference))return false;
        Kernel converted;
        if(!converted.prepareFromExistingPlan(source))return false;
        // converted and source are setup-local; the owner retains one power
        // coefficient table and only the 40-byte scalar conversion summary.
        if(!detail::CachedPower9Access::prepareProjected(cache_,histories,maximumMagnitude,
                converted))return false;
        summary_=converted.summary();return true;
    }
    // Explicit reference-projection scratch policy. All conversion, bound,
    // frame allocation, owner/reset and processing behavior stays on prepare.
    template<class Reference>
    bool prepareHeapStaged(const Histories& histories,float maximumMagnitude,const Reference& reference){
        typename Cache::Plan source;
        if(!source.prepareHeapStaged(reference))return false;
        return prepare(histories,maximumMagnitude,source);
    }
    bool reset(const Histories& histories)noexcept{return cache_.reset(histories);}
    bool pushAfterWrite(const Histories& histories)noexcept{return cache_.pushAfterWrite(histories);}
    bool tryRead(const Histories& histories,double age,Values& output)const noexcept{
        // This full-owner checked read stays available after session exhaustion.
        return detail::CachedPower9Access::tryRead(cache_,histories,age,output,Evaluator{});
    }
    class ReadSession {
    public:
        ReadSession()=default;
        explicit operator bool()const noexcept{return owner_&&bool(session_);}
        bool validate()const noexcept{return owner_&&session_.validate();}
        bool tryReadTentative(double age,Values& output)const noexcept{
            return owner_&&detail::CachedPower9Access::tryReadTentative(
                owner_->cache_,session_,age,output,Evaluator{});
        }
    private:
        friend class CachedPower9History;
        ReadSession(const CachedPower9History* owner,const typename Cache::ReadSession& session)noexcept
            :owner_(owner),session_(session){}
        const CachedPower9History* owner_=nullptr;
        typename Cache::ReadSession session_{};
    };
    ReadSession beginReadSession(const Histories& histories)const & noexcept{
        const auto session=cache_.beginReadSession(histories);
        if(!session)return {};
        return ReadSession(this,session);
    }
    ReadSession beginReadSession(const Histories&)const &&=delete;
    std::size_t derivedBytes()const noexcept{return cache_.derivedBytes();}
    const Coefficients& powerCoefficients()const noexcept{return cache_.plan().coefficients();}
    const ConversionSummary& conversionSummary()const noexcept{return summary_;}
private:
    Cache cache_;
    ConversionSummary summary_{};
};
} // namespace dsp_lab::runtime
