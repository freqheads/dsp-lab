#include <dsp_lab/runtime_pair.hpp>
#include <dsp_lab/runtime_idle.hpp>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <limits>
namespace {
void check(bool value){if(!value)std::abort();}
bool same(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
}
int main(){
    using dsp_lab::runtime::DoublePair;
    std::uint32_t random=0x434dad;
    for(int i=0;i<100000;++i){
        auto next=[&](){random^=random<<13;random^=random>>17;random^=random<<5;return double(int(random%200001)-100000)*.003;};
        const double a=next(),b=next(),c=next()+.00031,d=next()+.00017;
        const DoublePair x(a,b),y(c,d);
        check(same((x+y)[0],a+c)&&same((x+y)[1],b+d));
        check(same((x-y)[0],a-c)&&same((x-y)[1],b-d));
        check(same((x*y)[0],a*c)&&same((x*y)[1],b*d));
        check(same((x/y)[0],a/c)&&same((x/y)[1],b/d));
        check(same(maximum(x,y)[0],std::max(a,c))&&same(maximum(x,y)[1],std::max(b,d)));

    }
    const double nan=std::numeric_limits<double>::quiet_NaN();
    for(double a:{0.,-0.,nan,1.,-1.,std::numeric_limits<double>::infinity()})
        for(double b:{0.,-0.,nan,1.,-1.})check(same(maximum(DoublePair(a,b),DoublePair(b,a))[0],std::max(a,b)));
    dsp_lab::runtime::ExactZeroInputCache<double,std::array<double,2>> cache;
    std::array<double,4> state{};std::array<double,2> result{{-0.,0.}};
    check(!cache.canReuse(0.));cache.observe(0.,state,state,result);
    check(cache.canReuse(0.)&&!cache.canReuse(-0.)&&!cache.canReuse(1.)&&!cache.canReuse(nan));
    check(same(cache.output()[0],-0.));cache.invalidate();check(!cache.canReuse(0.));
    auto other=state;other[2]=-0.;cache.observe(0.,state,other,result);check(!cache.valid());
    other[2]=1.;cache.observe(0.,state,other,result);check(!cache.valid());
    cache.observe(-0.,state,state,result);check(!cache.valid());
    std::puts("paired arithmetic and exact zero-input certificates pass");
}
