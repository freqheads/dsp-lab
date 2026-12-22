#include <dsp_lab/runtime_filters.hpp>
#include <dsp_lab/runtime_pair.hpp>
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <type_traits>

template<class T> T lanes(double a,double b) {
    if constexpr(std::is_same_v<T,double>)return a;
    else return T(a,b);
}
template<class T> double lane(T x,unsigned c) {
    if constexpr(std::is_same_v<T,double>)return x;
    else return x[c];
}
bool same(double a,double b){return std::memcmp(&a,&b,sizeof a)==0;}

template<class T> bool exercise() {
    constexpr unsigned width=std::is_same_v<T,double>?1:2;
    const T b0=lanes<T>(.5,.25),b1=lanes<T>(-.8,.1),b2=lanes<T>(.3,-.2);
    const T a1=lanes<T>(-.6,.2),a2=lanes<T>(.2,.1);
    for(unsigned mode=0;mode<4;++mode)for(std::size_t n:{0u,1u,2u,31u,32u,33u,37u,128u,511u}) {
        std::array<T,511> samples{};
        std::array<std::array<double,2>,511> expected{};
        std::array<std::array<double,2>,4> state{};
        for(unsigned c=0;c<width;++c) {
            state[0][c]=mode==0?-0.:.2;state[1][c]=mode==0?0.:-.3;
            state[2][c]=mode==0?-0.:.1;state[3][c]=mode==0?0.:-.2;
        }
        T x1=lanes<T>(state[0][0],state[0][1]),x2=lanes<T>(state[1][0],state[1][1]);
        T y2=lanes<T>(state[2][0],state[2][1]),y1=lanes<T>(state[3][0],state[3][1]);
        for(std::size_t i=0;i<n;++i) {
            for(unsigned c=0;c<width;++c) {
                const double x=mode==0?((i+c)%2?-0.:0.):mode==1?double(int((i*31+c*7)%127)-63)*.01:
                    mode==2?((i+c)%2?-1e-310:1e-310):((i+c)%2?-1e100:1e100);
                expected[i][c]=x;
            }
            samples[i]=lanes<T>(expected[i][0],expected[i][1]);
        }
        // Independent original scalar branch equations; compare every sample
        // and all four histories, including signed zeros and subnormal tails.
        for(std::size_t i=0;i<n;++i)for(unsigned c=0;c<width;++c) {
            const double input=expected[i][c];
            const double delayed=lane(b2,c)*state[1][c];
            const double direct=lane(b0,c)*input;
            const double previous=lane(b1,c)*state[0][c];
            const double feedback=lane(a2,c)*state[2][c]+lane(a1,c)*state[3][c];
            const double output=((direct+previous)-feedback)+delayed;
            state[1][c]=state[0][c];state[0][c]=input;
            state[2][c]=state[3][c];state[3][c]=output;expected[i][c]=output;
        }
        if(n==0)dsp_lab::runtime::biquadDf1DelayedLastBlock<T>(nullptr,0,b0,b1,b2,a1,a2,x1,x2,y2,y1);
        for(std::size_t at=0;at<n;) {
            const auto count=std::min<std::size_t>(n-at,at%2?37:32);
            dsp_lab::runtime::biquadDf1DelayedLastBlock(samples.data()+at,count,b0,b1,b2,a1,a2,x1,x2,y2,y1);
            at+=count;
        }
        for(std::size_t i=0;i<n;++i)for(unsigned c=0;c<width;++c)if(!same(lane(samples[i],c),expected[i][c]))return false;
        for(unsigned c=0;c<width;++c)if(!same(lane(x1,c),state[0][c])||!same(lane(x2,c),state[1][c])||
            !same(lane(y2,c),state[2][c])||!same(lane(y1,c),state[3][c]))return false;
    }
    return true;
}
int main(){if(!exercise<double>()||!exercise<dsp_lab::runtime::DoublePair>())return 1;std::puts("delayed-last block contracts passed");}
