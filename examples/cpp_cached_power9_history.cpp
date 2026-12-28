// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_cached_power9_history.hpp>
#include <array>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>

namespace rt=dsp_lab::runtime;
using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
using Ages=std::array<double,3>;

template<class Cache>
using Batch=std::array<typename Cache::Values,3>;

// Serialized access only. Raw owners/cache outlive this borrowed session.
// A successful original read stages BOTH channels. Nothing becomes externally
// visible until every read succeeds and the entire session is validated.
template<class Cache>
static bool readBatch(const Reader& original,const typename Cache::Histories& raw,
                      const Ages& ages,const typename Cache::ReadSession& session,
                      Batch<Cache>& published,unsigned& originalReads){
    Batch<Cache> staged{};
    const bool started=bool(session);
    const auto fallback=[&](std::size_t i){
        ++originalReads;
        for(std::size_t channel=0;channel<2;++channel)
            if(!original.readHistory(raw[channel]->underlying(),raw[channel]->capacity(),
                                     ages[i],staged[i][channel]))return false;
        return true;
    };
    for(std::size_t i=0;i<ages.size();++i)
        if(!started||!session.tryReadTentative(ages[i],staged[i]))
            if(!fallback(i))return false;
    // Raw-only writes may not invalidate bool(session). Do not omit this test,
    // and do not make it conditional on a later value of bool(session).
    if(started&&!session.validate())
        for(std::size_t i=0;i<ages.size();++i)
            if(!fallback(i))return false;
    published=staged;
    return true;
}

template<rt::CachedPower9Evaluation Evaluation>
static bool demonstrate(){
    using Cache=rt::CachedPower9History<Evaluation,rt::CachedChebyshevBackend::neon>;
    // SETUP ONLY: a large prepared reader and the cache's derived ring may
    // allocate. Projection also requires adequate setup-thread stack space.
    auto original=std::make_unique<Reader>();
    if(!original->prepare(1.,rt::SincPhaseInterpolation::linear))return false;
    typename Cache::History left,right;
    if(!left.prepare(160,8.f)||!right.prepare(160,8.f))return false;
    const typename Cache::Histories raw{&left,&right};
    Cache cache;
    if(!cache.prepare(raw,8.f,*original))return false;

    // PROCESS: every successful paired raw write gets exactly one cache push.
    for(unsigned i=0;i<200;++i)
        if(!left.write(float(i%13)/32.f)||!right.write(-float(i%7)/64.f)||
           !cache.pushAfterWrite(raw))return false;
    const Ages ages{32.125,64.5,126.75};
    Batch<Cache> published{};
    unsigned originalReads=0;
    if(!readBatch<Cache>(*original,raw,ages,cache.beginReadSession(raw),
                         published,originalReads)||originalReads!=0)return false;
    for(const auto& pair:published)for(double value:pair)
        if(!std::isfinite(value))return false;

    // A raw-only write leaves the older derived frames. Tentative reads are
    // private; final validation replaces the WHOLE batch with original reads.
    const auto stale=cache.beginReadSession(raw);
    if(!left.write(.5f)||!right.write(-.25f))return false;
    originalReads=0;
    if(!readBatch<Cache>(*original,raw,ages,stale,published,originalReads)||
       originalReads!=ages.size())return false;
    for(std::size_t i=0;i<ages.size();++i)for(std::size_t c=0;c<2;++c){
        double expected=0.;
        if(!original->readHistory(raw[c]->underlying(),raw[c]->capacity(),
                                  ages[i],expected)||published[i][c]!=expected)return false;
    }

    // An invalid original read must not partially overwrite published output.
    const auto saved=published;
    const Ages invalid{32.125,-1.,126.75};
    if(readBatch<Cache>(*original,raw,invalid,{},published,originalReads)||
       published!=saved)return false;
    // compiledBackend describes PUSH, while Estrin's evaluation backend is
    // portableFma even when that push uses ARM64 NEON.
    static_assert(Evaluation!=rt::CachedPower9Evaluation::estrinFma||
                  Cache::compiledEvaluationBackend()==rt::CachedChebyshevBackend::portableFma);
    std::puts(Evaluation==rt::CachedPower9Evaluation::hornerFma
        ? "Power9 Horner: staged publication and complete fallback passed"
        : "Power9 Estrin: staged publication and complete fallback passed");
    return true;
}

int main(){
    // Observe this example's finite FP scope without changing host FP flags.
    if(std::fegetround()!=FE_TONEAREST)return 1;
#if defined(__aarch64__)
    std::uint64_t fpcr;asm volatile("mrs %0, fpcr":"=r"(fpcr));
    if(fpcr&(std::uint64_t(1)<<24))return 1;
#endif
    if(!demonstrate<rt::CachedPower9Evaluation::hornerFma>())return 2;
    if(!demonstrate<rt::CachedPower9Evaluation::estrinFma>())return 3;
    return std::fegetround()==FE_TONEAREST?0:4;
}
