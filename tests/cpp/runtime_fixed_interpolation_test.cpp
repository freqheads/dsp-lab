#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <dsp_lab/runtime_integer.hpp>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <random>
int main() {
    namespace rt=dsp_lab::runtime;
    constexpr std::array<std::int32_t,7> edges{{-8388608,-8388607,-1,0,1,8388606,8388607}};
    const auto check=[](std::int32_t a,std::int32_t b,std::int32_t f) {
        const auto result=rt::interpolateSigned24Accumulator(a,b,f);
        const long double expected=(static_cast<long double>(a)*(1.0L-static_cast<long double>(f)/8388608.0L)+
            static_cast<long double>(b)*f/8388608.0L)*16777216.0L;
        assert(result==static_cast<std::int64_t>(expected));
        assert(rt::interpolateSigned24Accumulator(a,a,f)==std::int64_t(a)*16777216);
        assert(rt::interpolateSigned24Accumulator(a,b,0)==std::int64_t(a)*16777216);
    };
    for(auto a:edges)for(auto b:edges)for(auto f:edges)check(a,b,f);
    std::mt19937 random(240028);std::uniform_int_distribution<std::int32_t> words(-8388608,8388607);
    for(unsigned i=0;i<100000;++i)check(words(random),words(random),words(random));
    // Exact sub-word residues survive; output transfer policy stays separate.
    const auto negativeHalf=rt::interpolateSigned24Accumulator(0,1,-4194304);
    assert(negativeHalf==-8388608);
    assert((rt::floorShiftClampI64x2<24,24>({negativeHalf,0})[0]==-1));
    assert((rt::roundShiftEvenClampI64x2<24,24>({negativeHalf,0})[0]==0));
    const auto extrapolated=rt::interpolateSigned24Accumulator(8388607,-8388608,-8388608);
    assert(extrapolated>std::int64_t(8388607)*16777216);
}
