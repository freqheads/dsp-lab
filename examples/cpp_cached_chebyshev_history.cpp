// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <array>
#include <memory>
int main(){
    namespace rt=dsp_lab::runtime;
    using Reader=rt::FloatStoredSincReader<double,64,1024,256>;
    using Cache=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::float32Fma,
        rt::CachedChebyshevBackend::portableFma>;
    auto reader=std::make_unique<Reader>();
    rt::CertifiedDelayHistory<float> left,right;Cache cache;
    const Cache::Histories histories{&left,&right};
    if(!left.prepare(160,1.f)||!right.prepare(160,1.f)||
       !reader->prepare(1.,rt::SincPhaseInterpolation::linear)||
       !cache.prepare(histories,1.f,*reader))return 1;
    for(unsigned i=0;i<200;++i){
        if(!left.write(.25f)||!right.write(-.125f))return 2;
        (void)cache.pushAfterWrite(histories);
    }
    Cache::Values values{};
    if(!cache.tryRead(histories,64.5,values)){
        Cache::Values next{};
        for(std::size_t c=0;c<2;++c)
            if(!reader->readHistory(histories[c]->underlying(),160,64.5,next[c]))return 3;
        values=next;
    }
    return values[0]>.24&&values[1]<-.12?0:4;
}
