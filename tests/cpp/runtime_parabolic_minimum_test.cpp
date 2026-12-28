// Independent polynomial/domain contracts and closed-form harmonic CMNDF
// illustrations. No sampled audio, tracker instance, plugin or file I/O.
#include <dsp_lab/runtime_parabolic_minimum.hpp>
#include <algorithm>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <vector>

namespace {
bool tracking=false;
unsigned allocations=0,frees=0,checks=0,failures=0;
void check(bool ok,const char* label){++checks;if(!ok){++failures;std::fprintf(stderr,"FAIL: %s\n",label);}}
bool bits(double a,double b){return std::memcmp(&a,&b,sizeof(a))==0;}
struct Controls{int round=0;std::uint64_t native=0;};
Controls controls(){
    Controls c;c.round=std::fegetround();
#if defined(__aarch64__)
    __asm__ volatile("mrs %0,fpcr":"=r"(c.native));
#elif defined(__SSE__)
    std::uint32_t mxcsr=0;__asm__ volatile("stmxcsr %0":"=m"(mxcsr));c.native=mxcsr&~std::uint64_t(63);
#endif
    return c;
}
bool same(Controls a,Controls b){return a.round==b.round&&a.native==b.native;}
using namespace dsp_lab::runtime::experimental;

void knownPolynomials(){
    // q(x)=1/64+(x-1/4)^2/8. All constants and its vertex are exact dyadics.
    const auto q=refineParabolicMinimum3Point(27./128.,3./128.,11./128.,-.5,.5);
    check(q.usable&&q.refined(),"Known nonnegative convex quadratic is usable");
    check(q.offset==.25&&q.value==1./64.,"Independent exact vertex ordinate and abscissa");
    const auto forced=refineParabolicMinimum3Point(27./128.,3./128.,11./128.,.375,.5);
    check(forced.refined()&&forced.offset==.375&&forced.value==9./512.,"Forced positive range evaluates original polynomial");
    const auto singleton=refineParabolicMinimum3Point(27./128.,3./128.,11./128.,.5,.5);
    check(singleton.refined()&&singleton.offset==.5&&singleton.value==3./128.,"Singleton range is an evaluation point");
    // q(x)=(x-1)^2+1/16. Vertex lies outside the half-sample domain.
    // q(.5)=5/16, whereas the unconstrained-vertex shortcut would give9/16.
    const auto clipped=refineParabolicMinimum3Point(65./16.,17./16.,1./16.,-.5,.5);
    check(clipped.refined()&&clipped.offset==.5&&clipped.value==5./16.,"Clipped vertex uses full quadratic, not shortcut");
    // q(x)=x*x+1/32; forced bounds exclude its actual vertex at0.
    const auto larger=refineParabolicMinimum3Point(33./32.,1./32.,33./32.,.25,.5);
    check(larger.refined()&&larger.value==3./32.&&larger.value>1./32.,"Forced range can legitimately exceed center");
    for(int i=0;i<41;++i){
        const double vertex=-.5+i/40.;
        const double a=.125+2.*(-1.-vertex)*(-1.-vertex);
        const double b=.125+2.*vertex*vertex;
        const double c=.125+2.*(1.-vertex)*(1.-vertex);
        const auto r=refineParabolicMinimum3Point(a,b,c,-.5,.5);
        check(r.refined()&&std::abs(r.offset-vertex)<3.e-15&&std::abs(r.value-.125)<3.e-15,
              "Family of independently constructed convex quadratic vertices");
    }
}

void refusals(){
    const double nan=std::numeric_limits<double>::quiet_NaN();
    const double inf=std::numeric_limits<double>::infinity();
    for(double center:{-.01,nan,inf}){
        const auto r=refineParabolicMinimum3Point(1.,center,1.,-.5,.5);
        check(!r.usable&&!r.refined()&&r.status==ParabolicMinimumStatus::rawInvalidCenter&&bits(r.value,center)&&r.offset==0.,
              "Invalid center is preserved raw and unusable");
    }
    for(double other:{-.01,nan,inf}){
        for(bool left:{false,true}){
            const auto r=refineParabolicMinimum3Point(left?other:1.,.03125,left?1.:other,-.5,.5);
            check(r.usable&&!r.refined()&&r.value==.03125&&r.offset==0.&&r.status==ParabolicMinimumStatus::rawInvalidNeighbors,
                  "Invalid neighbor uses observed center, never optimistic zero");
        }
    }
    const double bounds[][2]={{-.5001,.5},{-.5,.5001},{.25,-.25},{nan,.5},{-.5,inf}};
    for(const auto& bound:bounds){
        const auto r=refineParabolicMinimum3Point(1.,.125,1.,bound[0],bound[1]);
        check(r.usable&&!r.refined()&&r.value==.125&&r.status==ParabolicMinimumStatus::rawInvalidBounds,"Invalid bounds fall back raw");
    }
    for(const auto& triple:std::vector<std::vector<double>>{{.25,.25,.25},{.125,.25,.125}}){
        const auto r=refineParabolicMinimum3Point(triple[0],triple[1],triple[2],.25,.5);
        check(r.usable&&!r.refined()&&r.value==triple[1]&&r.offset==0.&&r.status==ParabolicMinimumStatus::rawUnsupportedCurvature,
              "Flat/concave refusal offset0 is not a qualified forced-range minimum");
    }
    const auto negative=refineParabolicMinimum3Point(1.,.01,.02,-.5,.5);
    check(negative.usable&&!negative.refined()&&bits(negative.value,.01)&&negative.offset==0.&&negative.status==ParabolicMinimumStatus::rawNegativeValue,
          "Asymmetric nonnegative triplet with negative fitted minimum preserves center");
    const auto overflow=refineParabolicMinimum3Point(std::numeric_limits<double>::max(),.125,std::numeric_limits<double>::max(),-.5,.5);
    check(overflow.usable&&!overflow.refined()&&overflow.value==.125&&overflow.status==ParabolicMinimumStatus::rawUnsupportedMagnitude,
          "Unsupported magnitude refuses curvature overflow before arithmetic");
    const double safe=std::numeric_limits<double>::max()/4.;
    const auto boundary=refineParabolicMinimum3Point(safe,.125,safe,-.5,.5);
    check(boundary.usable&&boundary.refined()&&boundary.offset==0.&&boundary.value==.125,
          "Exactly DBL_MAX/4 remains eligible for independent symmetric quadratic");
    const auto above=refineParabolicMinimum3Point(std::nextafter(safe,inf),.125,safe,-.5,.5);
    check(above.usable&&!above.refined()&&above.value==.125&&above.status==ParabolicMinimumStatus::rawUnsupportedMagnitude,
          "Nextafter DBL_MAX/4 is conservatively raw under every rounding mode");
    const auto tiny=refineParabolicMinimum3Point(1.,.5,std::numeric_limits<double>::denorm_min(),-.5,.5);
    check(tiny.usable&&!tiny.refined()&&tiny.value==.5,"Unrepresentable free offset or flushed curvature falls back raw");
    const double minusZero=-0.;
    const auto zero=refineParabolicMinimum3Point(minusZero,minusZero,minusZero,.25,.5);
    check(zero.usable&&!zero.refined()&&bits(zero.value,minusZero),"Raw fallback preserves observed signed-zero center");
}

struct Selection{double rawHz=0.,refinedHz=0.,firstConfidence=0.;};
Selection harmonicModel(double rate,double f0,int harmonics){
    // Phase/period-average squared difference, derived from orthogonality of
    // harmonics. This is NOT the production finite-window rolling estimator.
    const auto first=std::size_t(std::floor(rate/1000.)),last=std::size_t(std::floor(rate/65.));
    const long double tau=6.283185307179586476925286766559L;
    std::vector<double> curve(last+2,1.);long double cumulative=0.;
    for(std::size_t lag=1;lag<=last+1;++lag){
        long double difference=0.;
        for(int k=1;k<=harmonics;++k)difference+=1.-std::cos(tau*k*f0*lag/rate);
        cumulative+=difference;curve[lag]=double(difference*lag/cumulative);
    }
    const double rawMinimum=*std::min_element(curve.begin()+std::ptrdiff_t(first),curve.begin()+std::ptrdiff_t(last+1));
    struct Trough{std::size_t lag;double b,score,offset;};
    std::vector<Trough> troughs;double refinedMinimum=std::numeric_limits<double>::infinity();
    for(std::size_t lag=first;lag<=last;++lag){
        const double a=curve[lag-1],b=curve[lag],c=curve[lag+1];
        if(!((lag==first||b<=a)&&(lag==last||b<c)))continue;
        const auto fit=refineParabolicMinimum3Point(a,b,c,-.5,.5);
        const double score=fit.refined()?fit.value:b;
        const double den=a-2.*b+c;
        const double offset=den>0.?std::clamp(.5*(a-c)/den,-.5,.5):0.;
        refinedMinimum=std::min(refinedMinimum,score);troughs.push_back({lag,b,score,offset});
    }
    Selection selected;
    auto nearest=troughs.begin();
    for(auto it=troughs.begin();it!=troughs.end();++it){
        if(std::abs(double(it->lag)-rate/f0)<std::abs(double(nearest->lag)-rate/f0))nearest=it;
        if(1.-it->b<.90)continue; // Integer confidence remains literal and independent.
        if(!selected.rawHz&&it->b<=rawMinimum+.01)selected.rawHz=rate/(it->lag+it->offset);
        if(!selected.refinedHz&&it->score<=refinedMinimum+.01)selected.refinedHz=rate/(it->lag+it->offset);
    }
    selected.firstConfidence=1.-nearest->b;
    return selected;
}

void harmonicCounterexamples(){
    const auto full=harmonicModel(44100.,220.,20);
    check(std::abs(full.rawHz-110.)<.1&&std::abs(full.refinedHz-220.)<.1&&full.firstConfidence>.90,
          "Full-rate rich stationary curve exposes integer-lag ranking bias with unchanged confidence");
    const auto lower=harmonicModel(22050.,800.,5);
    check(std::abs(lower.rawHz-400.)<1.&&std::abs(lower.refinedHz-800.)<1.&&lower.firstConfidence>.90,
          "Lower-rate stationary curve supports ranking hypothesis, not historical096 causality");
    const auto gate=harmonicModel(22050.,800.,8);
    check(gate.firstConfidence<.90&&std::abs(gate.rawHz-400.)<1.&&std::abs(gate.refinedHz-400.)<1.,
          "Refined rank cannot rescue a center failing unchanged integer-confidence gate");
    const auto null=harmonicModel(44100.,220.,1);
    check(std::abs(null.rawHz-220.)<.1&&std::abs(null.refinedHz-220.)<.1,"Pure-tone null already chooses first period");
}
}

void* operator new(std::size_t n){if(tracking)++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{if(p&&tracking)++frees;std::free(p);}
void operator delete[](void* p)noexcept{::operator delete(p);}
void operator delete(void* p,std::size_t)noexcept{::operator delete(p);}
void operator delete[](void* p,std::size_t)noexcept{::operator delete(p);}

int main(){
    std::fenv_t original;std::fegetenv(&original);
    for(int rounding:{FE_TONEAREST,FE_DOWNWARD,FE_UPWARD,FE_TOWARDZERO}){
        check(std::fesetround(rounding)==0,"Select test rounding mode");const auto before=controls();
        knownPolynomials();refusals();check(same(before,controls()),"Helper preserves caller floating-point controls");
    }
    std::fesetround(FE_TONEAREST);harmonicCounterexamples();
    tracking=true;
    for(int i=0;i<1000;++i){const auto r=refineParabolicMinimum3Point(27./128.,3./128.,11./128.,-.5,.5);check(r.refined(),"Allocation audit calls execute");}
    tracking=false;const unsigned helperAllocations=allocations,helperFrees=frees;
    check(helperAllocations==0&&helperFrees==0,"Helper allocates/frees no C++ storage");
    tracking=true;void* volatile p=::operator new(8);::operator delete(p);tracking=false;
    check(allocations==1&&frees==1,"Allocation interception positive control");
    std::fesetenv(&original);
    std::printf("{\"schema\":\"dsp-lab-parabolic-minimum-contracts-v1\",\"checks\":%u,\"failures\":%u,\"passed\":%s,\"helper_allocations\":%u,\"helper_frees\":%u,\"stationary_models_are_not_audio_or_tracker_runs\":true}\n",checks,failures,failures?"false":"true",helperAllocations,helperFrees);
    return failures?1:0;
}
