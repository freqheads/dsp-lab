#include <dsp_lab/runtime_cached_chebyshev_history.hpp>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cfenv>
#include <memory>
#include <type_traits>
namespace rt=dsp_lab::runtime;
static std::size_t checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"%d: %s\n",__LINE__,#x);std::abort();}}while(0)
using D=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>;
using F=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::portableFma>;
using N=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::float32Fma,rt::CachedChebyshevBackend::neon>;
static_assert(!std::is_copy_constructible_v<D> && !std::is_move_constructible_v<D>);
static_assert(!std::is_copy_constructible_v<rt::CertifiedDelayHistory<float>>);
static std::uint64_t bits(double v){std::uint64_t b;std::memcpy(&b,&v,8);return b;}
int main(){
    auto reader=std::make_unique<rt::FloatStoredSincReader<double,64,1024,256>>();
    auto strict=std::make_unique<rt::WindowedSincReader<double>>();
    auto bank=std::make_unique<std::array<double,1025*64>>();bank->fill(123.25);
    CHECK(!reader->exportLinearCoefficientBank(*bank));for(double v:*bank)CHECK(v==123.25);
    CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::nearest));
    CHECK(!reader->exportLinearCoefficientBank(*bank));for(double v:*bank)CHECK(v==123.25);
    CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
    CHECK(strict->prepare(1.,rt::SincPhaseInterpolation::linear));
    auto original=std::make_unique<std::array<double,1025*64>>();
    CHECK(reader->exportLinearCoefficientBank(*bank));CHECK(strict->exportLinearCoefficientBank(*original));
    CHECK(std::memcmp(bank->data(),original->data(),sizeof(*bank))==0);
    rt::ChebyshevSincBasisPlan<9> plan;CHECK(plan.prepare(*reader));const auto prior=plan.coefficients();
    // Prepared coefficient differences retain the full double export. Cache
    // projection must use that bank, including transactional setup failures.
    CHECK(std::fegetround()==FE_TONEAREST);
    auto prepared=std::make_unique<rt::PreparedFloatDeltaSincReader<double,64,1024,256>>();
    rt::ChebyshevSincBasisPlan<9> preparedPlan;
    CHECK(!preparedPlan.prepare(*prepared));CHECK(!preparedPlan.ready());
    CHECK(prepared->prepare(1.,rt::SincPhaseInterpolation::linear,
        rt::SincFloatDeltaPolicy::roundToNearestLifetime));
    CHECK(prepared->preparedFloatDeltasReady());CHECK(preparedPlan.prepare(*prepared));
    CHECK(std::memcmp(prior.data(),preparedPlan.coefficients().data(),sizeof(prior))==0);
    CHECK(bits(plan.absoluteCoefficientSum())==bits(preparedPlan.absoluteCoefficientSum()));
    CHECK(prepared->prepare(1.,rt::SincPhaseInterpolation::nearest,
        rt::SincFloatDeltaPolicy::roundToNearestLifetime));
    CHECK(!preparedPlan.prepare(*prepared));
    CHECK(std::memcmp(prior.data(),preparedPlan.coefficients().data(),sizeof(prior))==0);
    CHECK(prepared->prepare(1.,rt::SincPhaseInterpolation::linear,
        rt::SincFloatDeltaPolicy::roundToNearestLifetime));
    CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::nearest));CHECK(!plan.prepare(*reader));
    CHECK(std::memcmp(prior.data(),plan.coefficients().data(),sizeof(prior))==0);
    CHECK(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
    rt::CertifiedDelayHistory<float> left,right;CHECK(left.prepare(160,8.f));CHECK(right.prepare(160,8.f));
    const D::Histories h{&left,&right};D d,preparedD;F f,preparedF;N n,preparedN;
    CHECK(d.prepare(h,8.f,*reader));CHECK(f.prepare(h,8.f,*reader));CHECK(n.prepare(h,8.f,*reader));
    CHECK(preparedD.prepare(h,8.f,*prepared));CHECK(preparedF.prepare(h,8.f,*prepared));CHECK(preparedN.prepare(h,8.f,*prepared));
    const auto marker=left.discontinuityEpoch();CHECK(marker==left.epoch());
    for(std::size_t i=0;i<300;++i){CHECK(left.write(float(int(i%19)-9)/32.f));CHECK(right.write(float(int(i%13)-6)/32.f));
        CHECK(d.pushAfterWrite(h));CHECK(f.pushAfterWrite(h));CHECK(n.pushAfterWrite(h));CHECK(left.discontinuityEpoch()==marker);
        CHECK(preparedD.pushAfterWrite(h));CHECK(preparedF.pushAfterWrite(h));CHECK(preparedN.pushAfterWrite(h));}
    std::size_t preparedHits=0;
    for(double age:{32.,32.5,64.125,126.75}){F::Values portable{},neon{};
        CHECK(f.tryRead(h,age,portable));CHECK(n.tryRead(h,age,neon));
        for(std::size_t c=0;c<2;++c)CHECK(bits(portable[c])==bits(neon[c]));
        const auto comparePrepared=[&](const auto& cache){F::Values values{123.,-321.};CHECK(cache.tryRead(h,age,values));
            for(std::size_t c=0;c<2;++c)CHECK(bits(values[c])==bits(portable[c]));};
        comparePrepared(preparedF);comparePrepared(preparedN);
        D::Values originalD{123.,-321.},candidateD=originalD;
        const bool originalOkay=d.tryRead(h,age,originalD),preparedOkay=preparedD.tryRead(h,age,candidateD);
        CHECK(originalOkay==preparedOkay);preparedHits+=preparedOkay;
        for(std::size_t c=0;c<2;++c)CHECK(bits(originalD[c])==bits(candidateD[c]));}
    CHECK(preparedHits>0);
    CHECK(left.reset());CHECK(left.discontinuityEpoch()==left.epoch());CHECK(left.discontinuityEpoch()!=marker);
    D::Values output{123.,-321.},guard=output;CHECK(!d.tryRead(h,64.5,output)&&output==guard);
    output=guard;CHECK(!preparedD.tryRead(h,64.5,output)&&output==guard);CHECK(preparedD.reset(h));
    output=guard;CHECK(!preparedD.tryRead(h,64.5,output)&&output==guard);
    CHECK(left.write(.25f));CHECK(right.write(-.25f));CHECK(d.pushAfterWrite(h));
    output=guard;CHECK(!d.tryRead(h,64.5,output)&&output==guard);
    // A small public epoch makes nonwrapping exhaustion practical to exercise.
    using Tiny=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,
        rt::CachedChebyshevBackend::portableFma,2,64,1024,1024,unsigned char>;
    Tiny::History a,b;CHECK(a.prepare(160,1.f));CHECK(b.prepare(160,1.f));
    Tiny tiny;Tiny::Histories owners{&a,&b};CHECK(tiny.prepare(owners,1.f,*reader));
    for(unsigned i=0;i<254;++i){CHECK(a.write(.25f));CHECK(b.write(-.25f));CHECK(tiny.pushAfterWrite(owners));}
    CHECK(a.epoch()==255&&a.discontinuityEpoch()==1);Tiny::Values before{};CHECK(tiny.tryRead(owners,64.5,before));
    CHECK(!a.write(.5f));CHECK(!a.reset());CHECK(!a.prepare(160,1.f));CHECK(a.epoch()==255&&a.discontinuityEpoch()==1);
    Tiny::Values after{};CHECK(tiny.tryRead(owners,64.5,after));CHECK(before==after);
    // Generic scalar/non-stereo shape is exercised with a separate short plan.
    using Three=rt::CachedChebyshevHistory<3,rt::CachedChebyshevPrecision::doubleFma,
        rt::CachedChebyshevBackend::neon,3,4,16,32>;
    static_assert(Three::compiledBackend()==rt::CachedChebyshevBackend::portableFma);
    rt::WindowedSincReader<double,4,16> shortReader;CHECK(shortReader.prepare(1.,rt::SincPhaseInterpolation::linear));
    std::array<Three::History,3> threeRaw;for(auto& raw:threeRaw)CHECK(raw.prepare(32,1.f));
    Three::Histories threeH{&threeRaw[0],&threeRaw[1],&threeRaw[2]};Three three;CHECK(three.prepare(threeH,1.f,shortReader));
    for(unsigned i=0;i<40;++i){for(std::size_t c=0;c<3;++c)CHECK(threeRaw[c].write(float(c+1)*.125f));CHECK(three.pushAfterWrite(threeH));}
    Three::Values constant{};CHECK(three.tryRead(threeH,8.5,constant));
    for(std::size_t c=0;c<3;++c)CHECK(std::abs(constant[c]-double(c+1)*.125)<1.e-14);
    std::printf("{\"pass\":true,\"checks\":%zu,\"epoch_exhaustion\":true,\"public_export\":true,\"portable_neon_exact\":true,\"scalar_three_channels\":true}\n",checks);
}
