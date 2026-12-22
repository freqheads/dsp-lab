// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_float_quantize.hpp>
#include <dsp_lab/runtime_fused_tdf2.hpp>
#include <dsp_lab/runtime_reflected_mapped.hpp>
#include <dsp_lab/runtime_tiny_state.hpp>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace rt = dsp_lab::runtime;
static float value(std::uint32_t b) {float x;std::memcpy(&x,&b,4);return x;}
static std::uint32_t bits(float x) {std::uint32_t b;std::memcpy(&b,&x,4);return b;}
int main() {
    auto quantize=[](float x){return rt::quantizePositiveFloat<7,true>(x);};
    for(auto b:{0u,0x80000000u,1u,0x007fffffu,0x80000001u,0xbf800000u,
                0x7f800000u,0xff800000u,0x7fc01234u,0xffc01234u,0x7f7fffffu})
        assert(bits(quantize(value(b)))==b);
    assert(bits(quantize(1.f))==bits(1.f));
    assert(bits(quantize(value(0x3f80003fu)))==0x3f800000u);
    assert(bits(quantize(value(0x3f800040u)))==0x3f800080u);
    assert(bits(rt::quantizePositiveFloat<7,false>(value(0x3f80007fu)))==0x3f800000u);
    for(std::uint32_t b=0x00800000u;b<0x7f800000u;b+=104729u) {
        const float x=value(b),y=quantize(x);
        assert(std::isfinite(y)&&y>0.f);
        assert(bits(quantize(y))==bits(y));
        assert(std::abs(double(y)/x-1.)<7.7e-6);
    }
    for(double x:{0.,-0.,1e-16,-1e-16,1.,-1.,
                  std::numeric_limits<double>::infinity(),
                  std::numeric_limits<double>::quiet_NaN()}) {
        double y=x;
        assert(!rt::pruneTinyState(y,1e-16));
        assert(std::memcmp(&x,&y,sizeof(x))==0);
    }
    for(double x:{1e-17,-1e-17,std::numeric_limits<double>::denorm_min()}) {
        const bool sign=std::signbit(x);
        assert(rt::pruneTinyState(x,1e-16));
        assert(x==0.&&std::signbit(x)==sign);
    }
    for(double threshold:{0.,-1.,std::numeric_limits<double>::infinity(),
                          std::numeric_limits<double>::quiet_NaN()}) {
        double x=1e-17;assert(!rt::pruneTinyState(x,threshold)&&x==1e-17);
    }
    // Independent analytic first-order impulse, represented as a biquad.
    for(double pole:{-.9,0.,.5,.99}) {
        double z1=0.,z2=0.;
        for(int i=0;i<1024;++i) {
            const double y=rt::biquadFusedTdf2(i==0?1.:0.,1.-pole,0.,0.,-pole,0.,z1,z2);
            assert(std::abs(y-(1.-pole)*std::pow(pole,i))<1e-13);
        }
        z1=z2=0.;
        assert(rt::biquadFusedTdf2(1.,1.-pole,0.,0.,-pole,0.,z1,z2)==1.-pole);
    }
    for(double mapping:{.1,1.,10.,1000.}) {
        const double k2=mapping*mapping;
        rt::ReflectedMappedDC a,b;
        assert(a.prepare({k2+1.+mapping,2.*(1.-k2),k2+1.-mapping},1.));
        assert(b.prepare({k2+1.-mapping,2.*(1.-k2),k2+1.+mapping},1.));
        for(double radius:{.25,.8,1.,2.})for(double phase:{.1,1.,2.,3.}) {
            const double u=k2*radius*radius,v=-2.*mapping*radius*std::cos(phase);
            rt::ReflectedMappedDC::Coefficients x{},y{};
            assert(a.design(u,v,x)&&b.design(u,-v,y));
            assert(x.b0==y.b0&&x.b1==y.b1&&x.b2==y.b2&&x.a1==y.a1&&x.a2==y.a2);
            const double numerator=x.b0+x.b1+x.b2,denominator=1.+x.a1+x.a2;
            assert(std::abs(numerator-denominator)<1e-12);
            rt::ReflectedMappedDC::PairCoefficients pair;
            assert(rt::ReflectedMappedDC::designPair(a,b,{u,u},{v,-v},pair));
            assert(pair.b0[0]==x.b0&&pair.b0[1]==y.b0);
            assert(pair.a1[0]==x.a1&&pair.a2[1]==y.a2);
        }
        rt::ReflectedMappedDC::Coefficients sentinel{1.,2.,3.,4.,5.},out=sentinel;
        assert(!a.design(std::numeric_limits<double>::infinity(),0.,out));
        assert(std::memcmp(&sentinel,&out,sizeof(out))==0);
        assert(!a.design(0.,1.,out));
        assert(std::memcmp(&sentinel,&out,sizeof(out))==0);
        assert(!a.prepare({1.,0.,1.},0.));
        assert(!a.valid()&&!a.design(1.,0.,out));
        assert(std::memcmp(&sentinel,&out,sizeof(out))==0);
    }
    std::puts("CPU arithmetic policy contracts pass");
}
