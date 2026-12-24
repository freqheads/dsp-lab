// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_resampling_float.hpp>
#include <cassert>
#include <cstring>
#include <limits>
#include <memory>
namespace rt=dsp_lab::runtime;
static std::uint64_t bits(double v){std::uint64_t b;std::memcpy(&b,&v,8);return b;}
int main(){
    auto reader=std::make_unique<rt::FloatStoredSincReader<double,64,1024,256>>();
    assert(reader->prepare(1.,rt::SincPhaseInterpolation::linear));
    const auto legacy=reader->withCoordinatePolicies<rt::SincGeometryPolicy::legacyLongDouble,rt::SincPeriodicWrapPolicy::legacyFmod>();
    const auto selected=reader->withCoordinatePolicies<rt::SincGeometryPolicy::exactIntegerWhenAvailable,rt::SincPeriodicWrapPolicy::skipWrappedNormal>();
    std::array<float,79> table{};for(std::size_t i=0;i<table.size();++i)table[i]=float(int(i%11)-5)/8.f;
    for(double position:{-1000.,-79.,-.25,-0.,0.,std::numeric_limits<double>::denorm_min(),.25,31.,78.999999,79.,1000.}){
        double a=123.,b=a,c=a;
        const auto x=reader->readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,rt::SincMixedBackend::portableFma>(table.data(),table.size(),position,a);
        const auto y=legacy.readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,rt::SincMixedBackend::portableFma>(table.data(),table.size(),position,b);
        const auto z=selected.readPeriodicWithPolicy<rt::SincMixedPrecision::float32Fma,rt::SincMixedBackend::portableFma>(table.data(),table.size(),position,c);
        assert(x==y&&y==z&&bits(a)==bits(b)&&bits(b)==bits(c));
    }
    for(double position:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
        double out=123.;assert(!selected.readPeriodic(table.data(),table.size(),position,out));assert(out==123.);
    }
    assert(rt::periodicCoordinateAlreadyWrapped(-0.,79.));assert(rt::periodicCoordinateAlreadyWrapped(.25,79.));
    assert(!rt::periodicCoordinateAlreadyWrapped(std::numeric_limits<double>::denorm_min(),79.));
    assert(!rt::periodicCoordinateAlreadyWrapped(-.25,79.));assert(!rt::periodicCoordinateAlreadyWrapped(79.,79.));
    for(std::size_t size:{0,1,16777215,16777216,16777217})
        assert(rt::detail::sincIntegerSizeExceedsBinaryPower<24>(size)==(size>16777216));
    // Existing views observe a successful reprepare's current bank, without
    // owning a stale bank snapshot or any reset state of their own.
    assert(reader->prepare(.63,rt::SincPhaseInterpolation::nearest));
    double a=123.,b=a;assert(reader->readPeriodic(table.data(),table.size(),3.25,a)==legacy.readPeriodic(table.data(),table.size(),3.25,b));assert(bits(a)==bits(b));
}
