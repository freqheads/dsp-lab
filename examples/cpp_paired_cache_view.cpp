// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <array>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <memory>
namespace rt=dsp_lab::runtime;
using Cache=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>;
using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
using Ages=std::array<double,3>;
using Batch=std::array<Cache::Values,3>;

// The cache and raw owners outlive this serialized borrow. Nothing from staged
// is used externally until the entire batch is ready and the view is validated.
static bool readBatch(const Reader& reader,const Cache::Histories& histories,
                      const Ages& ages,const Cache::PairedEvaluationView& view,
                      Batch& published,unsigned& originalReads){
    Batch staged{};
    const bool started=bool(view); // Save this; a later bool is not validation.
    const auto original=[&](std::size_t i){
        ++originalReads;
        for(std::size_t c=0;c<2;++c)
            if(!reader.readHistory(histories[c]->underlying(),histories[c]->capacity(),
                                   ages[i],staged[i][c]))return false;
        return true;
    };
    for(std::size_t i=0;i<ages.size();++i)
        if(!started||!view.tryReadTentative(ages[i],staged[i]))
            if(!original(i))return false; // Complete original paired read.
    if(started&&!view.validate())
        for(std::size_t i=0;i<ages.size();++i)
            if(!original(i))return false; // Discard/recompute the WHOLE batch.
    published=staged;
    return true;
}

int main(){
    // This example's finite numerical scope is round-to-nearest and ARM FZ0.
    // It observes the environment; it never changes process-wide FP flags.
    if(std::fegetround()!=FE_TONEAREST)return 1;
#if defined(__aarch64__)
    std::uint64_t fpcr;asm volatile("mrs %0, fpcr":"=r"(fpcr));
    if(fpcr&(std::uint64_t(1)<<24))return 1;
#endif
    // SETUP: the large reader is heap-owned; setup may allocate.
    auto reader=std::make_unique<Reader>();
    if(!reader->prepare(1.,rt::SincPhaseInterpolation::linear))return 2;
    Cache::History left,right;
    if(!left.prepare(160,8.f)||!right.prepare(160,8.f))return 3;
    const Cache::Histories histories{&left,&right};Cache cache;
    if(!cache.prepare(histories,8.f,*reader))return 4;
    for(unsigned i=0;i<200;++i)
        if(!left.write(float(i%13)/32.f)||!right.write(-float(i%7)/64.f)||
           !cache.pushAfterWrite(histories))return 5;
    const Ages ages{32.125,64.5,126.75};Batch published{};
    unsigned originalReads=0;
    if(!readBatch(*reader,histories,ages,cache.beginPairedEvaluationView(histories),
                  published,originalReads)||originalReads!=0)return 6;

    // A serialized raw-only write can leave tentative cached queries readable.
    // Final validation must catch it and replace every staged result.
    const auto stale=cache.beginPairedEvaluationView(histories);
    if(!left.write(.5f)||!right.write(-.25f))return 7;
    originalReads=0;
    if(!readBatch(*reader,histories,ages,stale,published,originalReads)||
       originalReads!=ages.size())return 8;
    for(std::size_t i=0;i<ages.size();++i)for(std::size_t c=0;c<2;++c){
        double expected=0.;
        if(!reader->readHistory(histories[c]->underlying(),histories[c]->capacity(),
                                ages[i],expected)||published[i][c]!=expected)return 9;
    }
    // A failed original read also leaves the previously published batch intact.
    const Batch saved=published;const Ages invalid{32.125,-1.,126.75};
    if(readBatch(*reader,histories,invalid,{},published,originalReads)||published!=saved)return 10;
    std::puts("Paired-view staged publication and complete fallback passed; no throughput claim");
}
