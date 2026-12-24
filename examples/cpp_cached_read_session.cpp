// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <array>
#include <cstdio>
#include <memory>
namespace rt=dsp_lab::runtime;
using Cache=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>;
int main(){
    auto reader=std::make_unique<rt::FloatStoredSincReader<double,64,1024,256>>();
    if(!reader->prepare(1.,rt::SincPhaseInterpolation::linear))return 1;
    Cache::History left,right;if(!left.prepare(160,8.f)||!right.prepare(160,8.f))return 2;
    const Cache::Histories histories{&left,&right};Cache cache;if(!cache.prepare(histories,8.f,*reader))return 3;
    for(unsigned i=0;i<200;++i){if(!left.write(.25f)||!right.write(-.125f)||!cache.pushAfterWrite(histories))return 4;}
    const std::array<double,3> ages{32.125,64.5,126.75};std::array<Cache::Values,3> staged{},published{};
    const auto session=cache.beginReadSession(histories);const bool started=bool(session);
    auto original=[&](std::size_t i){
        for(std::size_t c=0;c<2;++c)if(!reader->readHistory(histories[c]->underlying(),histories[c]->capacity(),ages[i],staged[i][c]))return false;
        return true;
    };
    for(std::size_t i=0;i<ages.size();++i)if(!started||!session.tryReadTentative(ages[i],staged[i]))if(!original(i))return 5;
    if(started&&!session.validate())for(std::size_t i=0;i<ages.size();++i)if(!original(i))return 6;
    published=staged; // The complete batch becomes public only after validation.
    for(auto v:published)if(std::abs(v[0]-.25)>1e-12||std::abs(v[1]+.125)>1e-12)return 7;
    std::puts("Final-validated cache read session passed; no throughput claim");
}
