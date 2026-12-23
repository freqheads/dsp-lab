// SPDX-License-Identifier: MIT
// Independent Toeplitz solve and expanded-IIR witnesses, not implementation copies.
#include <dsp_lab/runtime_lpc.hpp>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <vector>
namespace {
using namespace dsp_lab::runtime;
bool track=false;std::size_t allocations=0;
void check(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
void near(double a,long double b,double tol,const char* label){if(!std::isfinite(a)||std::fabs(a-b)>tol){std::fprintf(stderr,"FAIL: %s actual%.17g expected%.21Lg\n",label,a,b);std::exit(1);}}
bool same(const LpcModel& a,const LpcModel& b){return a.order==b.order&&a.a==b.a&&a.predictionError==b.predictionError&&a.valid==b.valid;}
LpcModel model(){LpcModel m;m.order=2;m.a[1]=-1.2;m.a[2]=.49;m.predictionError=1;m.valid=true;return m;}
std::vector<double> input(std::size_t count){std::vector<double> x(count);unsigned state=73;for(std::size_t i=0;i<count;++i){state=1664525*state+1013904223;x[i]=.2*std::sin(.12*i)+.1*std::cos(.033*i)+.02*(double(state)/4294967296.-.5);}return x;}
std::vector<long double> correlation(const std::vector<double>& x,std::size_t p,double load){std::vector<long double> r(p+1);for(std::size_t k=0;k<=p;++k){for(std::size_t n=k;n<x.size();++n)r[k]+=static_cast<long double>(x[n])*x[n-k];r[k]/=x.size();}r[0]*=1+static_cast<long double>(load);return r;}
std::vector<long double> solve(const std::vector<long double>& r,std::size_t p){
    std::vector<std::vector<long double>> matrix(p,std::vector<long double>(p+1));
    for(std::size_t i=0;i<p;++i){for(std::size_t j=0;j<p;++j)matrix[i][j]=r[i>j?i-j:j-i];matrix[i][p]=-r[i+1];}
    for(std::size_t col=0;col<p;++col){std::size_t pivot=col;for(std::size_t row=col+1;row<p;++row)if(std::fabs(matrix[row][col])>std::fabs(matrix[pivot][col]))pivot=row;std::swap(matrix[col],matrix[pivot]);check(matrix[col][col]!=0,"Toeplitz oracle nonsingular");const auto scale=matrix[col][col];for(std::size_t j=col;j<=p;++j)matrix[col][j]/=scale;for(std::size_t row=0;row<p;++row)if(row!=col){const auto factor=matrix[row][col];for(std::size_t j=col;j<=p;++j)matrix[row][j]-=factor*matrix[col][j];}}
    std::vector<long double> a(p+1,1);for(std::size_t i=0;i<p;++i)a[i+1]=matrix[i][p];return a;
}
void analysis(){
    const std::array<double,5> known{{1,2,3,4,5}};LpcModel m;
    check(analyzeLpc(known.data(),known.size(),1,0,.99,m),"order1 analytic model succeeds");near(m.a[1],-8.L/11,1e-15,"order1 coefficient");near(m.predictionError,57.L/11,1e-14,"order1 mean-square recursion error");
    const auto x=input(512);const auto before=x;
    for(std::size_t p:{1U,2U,8U,20U,24U}){check(analyzeLpc(x.data(),x.size(),p,1e-5,.9995,m),"bounded-order analysis succeeds");const auto r=correlation(x,p,1e-5);const auto expected=solve(r,p);long double error=r[0];for(std::size_t k=1;k<=p;++k){near(m.a[k],expected[k],2e-8,"Levinson agrees with independent dense Toeplitz solve");error+=expected[k]*r[k];}near(m.predictionError,error,2e-10,"prediction variance agrees with solved equations");
        std::array<long double,25> reduced{};for(std::size_t j=0;j<=p;++j)reduced[j]=m.a[j];
        for(std::size_t stage=p;stage>0;--stage){const auto reflection=reduced[stage];check(std::abs(reflection)<=.9995L+1e-8L,"independent Schur step-down confirms bounded reflections");const auto previous=reduced;for(std::size_t j=1;j<stage;++j)reduced[j]=(previous[j]-reflection*previous[stage-j])/(1-reflection*reflection);}
    }
    check(x==before,"analysis does not mutate caller samples");
    std::array<double,512> constant{};constant.fill(1.);
    check(analyzeLpc(constant.data(),constant.size(),1,0,.5,m),"explicit reflection clipping succeeds");near(m.a[1],-.5,0,"reflection limit is enforced");near(m.predictionError,.75,0,"clipped recursion variance is explicit");
}
void failures(){
    LpcModel out=model();const auto before=out;std::array<double,32> x{};x.fill(.2);
    check(!analyzeLpc(nullptr,32,2,0,.9,out)&&same(out,before),"null input failure transactional");
    for(int k=0;k<9;++k){auto data=x;std::size_t order=2,count=data.size();double load=0,limit=.9;switch(k){case 0:order=0;break;case 1:order=25;break;case 2:count=2;break;case 3:load=-1;break;case 4:limit=1;break;case 5:limit=0;break;case 6:data[4]=std::numeric_limits<double>::quiet_NaN();break;case 7:data.fill(0);break;case 8:data.fill(1e300);break;}check(!analyzeLpc(data.data(),count,order,load,limit,out),"bad/zero/unsafe analysis rejected");check(same(out,before),"failed analysis leaves complete model unchanged");}
    LpcInverse inverse,control;WarpedAllPole synth,reference;double a=0,b=0;
    for(int n=0;n<30;++n){check(inverse.process(.1, before,a)&&control.process(.1,before,b),"inverse primed");check(synth.process(.1,before,.2,a)&&reference.process(.1,before,.2,b),"synthesis primed");}
    for(int k=0;k<6;++k){auto bad=before;double in=.1,lambda=.2;switch(k){case 0:bad.valid=false;break;case 1:bad.a[0]=2;break;case 2:bad.order=25;break;case 3:bad.a[1]=std::numeric_limits<double>::infinity();break;case 4:in=std::numeric_limits<double>::quiet_NaN();break;case 5:bad.predictionError=-1;break;}a=173;check(!inverse.process(in,bad,a)&&a==173,"inverse failure leaves output unchanged");check(!synth.process(in,bad,lambda,a)&&a==173,"synthesis failure leaves output unchanged");check(inverse.process(.2,before,a)&&control.process(.2,before,b)&&a==b,"inverse state survives failure");check(synth.process(.2,before,.2,a)&&reference.process(.2,before,.2,b)&&a==b,"synthesis state survives failure");}
    for(double lambda:{-1.,1.,std::numeric_limits<double>::quiet_NaN()}){a=173;check(!synth.process(.1,before,lambda,a)&&a==173,"invalid lambda rejected transactionally");}
    auto singular=model();singular.order=1;singular.a[1]=2;a=173;check(!synth.process(.1,singular,.5,a)&&a==173,"singular affine solve is rejected");check(synth.process(.2,before,.2,a)&&reference.process(.2,before,.2,b)&&a==b,"all-pass state survives singular failure");
    auto one=model();one.order=1;one.a[1]=-.99;
    LpcInverse overflowInverse,cleanInverse;WarpedAllPole overflowSynthesis,cleanSynthesis;
    const double huge=std::numeric_limits<double>::max();
    check(overflowInverse.process(huge,one,a)&&cleanInverse.process(huge,one,b),"finite large inverse control accepted");
    a=173;check(!overflowInverse.process(-huge,one,a)&&a==173,"overflowing inverse leaves output untouched");
    check(overflowInverse.process(0,one,a)&&cleanInverse.process(0,one,b)&&a==b,"inverse history survives output overflow");
    check(overflowSynthesis.process(huge,one,0,a)&&cleanSynthesis.process(huge,one,0,b),"finite large synthesis control accepted");
    a=173;check(!overflowSynthesis.process(huge,one,0,a)&&a==173,"overflowing synthesis leaves output untouched");
    check(overflowSynthesis.process(0,one,0,a)&&cleanSynthesis.process(0,one,0,b)&&a==b,"synthesis history survives output overflow");
}
using Poly=std::vector<long double>;
Poly multiply(const Poly& a,const Poly& b){Poly out(a.size()+b.size()-1);for(std::size_t i=0;i<a.size();++i)for(std::size_t j=0;j<b.size();++j)out[i+j]+=a[i]*b[j];return out;}
Poly power(Poly a,std::size_t p){Poly out{1};for(std::size_t k=0;k<p;++k)out=multiply(out,a);return out;}
void warped(){
    const auto m=model();const auto stimulus=input(10000);
    for(double lambda:{-.6,-1./3,0.,1./3,.7}){
        const auto numerator=power({1,-lambda},m.order);auto denominator=numerator;
        for(std::size_t k=1;k<=m.order;++k){const auto term=multiply(power({-lambda,1},k),power({1,-lambda},m.order-k));for(std::size_t j=0;j<term.size();++j)denominator[j]+=m.a[k]*term[j];}
        WarpedAllPole synth;std::vector<long double> expected(stimulus.size());
        for(std::size_t n=0;n<stimulus.size();++n){long double y=0;for(std::size_t j=0;j<numerator.size()&&j<=n;++j)y+=numerator[j]*stimulus[n-j];for(std::size_t j=1;j<denominator.size()&&j<=n;++j)y-=denominator[j]*expected[n-j];expected[n]=y/denominator[0];double actual=0;check(synth.process(stimulus[n],m,lambda,actual),"warped stream finite");near(actual,expected[n],3e-12,"warped allpass solve agrees with independently expanded rational transfer");}
        synth.reset();double first=0;check(synth.process(stimulus[0],m,lambda,first),"reset permits fresh sample");near(first,stimulus[0]/denominator[0],1e-15,"reset clears every allpass history");
    }
}
void reconstruction(){
    const auto x=input(20000);LpcInverse inverse;WarpedAllPole synth;
    auto m=model();
    for(std::size_t n=0;n<x.size();++n){if(n%137==0){m.order=m.order==2?1:2;m.a[1]=m.order==1?-.6:-1.2;}double residual=0,restored=0;check(inverse.process(x[n],m,residual)&&synth.process(residual,m,0,restored),"causal inverse/synthesis accepted");near(restored,x[n],2e-13,"lambda0 reconstructs live input including stable model/order changes");}
    inverse.reset();synth.reset();double a=0,b=0;check(inverse.process(.2,m,a)&&synth.process(a,m,0,b),"reset reconstruction accepted");near(b,.2,1e-15,"reset returns zero histories");
}
void stateless(){
    const auto x=input(5000);const auto training=input(512);
    for(std::size_t order:{1U,2U,8U,20U,24U}){
        LpcModel m;check(analyzeLpc(training.data(),training.size(),order,1e-5,.9995,m),"stateless model prepared");
        LpcInverse stateful;std::array<double,25> history{};
        for(double sample:x){for(std::size_t k=history.size()-1;k>0;--k)history[k]=history[k-1];history[0]=sample;
            const auto original=history;double evaluated=0,streamed=0;
            check(evaluateLpcInverse(history.data(),history.size(),m,evaluated)&&stateful.process(sample,m,streamed),"stateless/current inverse evaluation accepted");
            near(evaluated,streamed,2e-14,"stateless history evaluation agrees with stateful inverse");
            long double dot=0;for(std::size_t k=0;k<=order;++k)dot+=static_cast<long double>(m.a[k])*history[k];
            near(evaluated,dot,2e-14,"stateless inverse agrees with independent polynomial dot");check(history==original,"stateless evaluator leaves raw history unchanged");
        }
    }
    auto m=model();std::array<double,25> history{};history[0]=.2;history[1]=.1;
    double value=173;check(!evaluateLpcInverse(nullptr,25,m,value)&&value==173,"null stateless history rejected transactionally");
    check(!evaluateLpcInverse(history.data(),m.order,m,value)&&value==173,"short stateless history rejected transactionally");
    history[24]=std::numeric_limits<double>::quiet_NaN();
    check(!evaluateLpcInverse(history.data(),history.size(),m,value)&&value==173,"nonfinite supplied extra span rejected");
    check(evaluateLpcInverse(history.data(),m.order+1,m,value),"only supplied span must be finite");
    history[24]=0;history[1]=std::numeric_limits<double>::infinity();value=173;
    check(!evaluateLpcInverse(history.data(),history.size(),m,value)&&value==173,"nonfinite active history rejected");
    history.fill(0);history[0]=std::numeric_limits<double>::max();history[1]=-history[0];m.order=1;m.a[1]=-.99;
    check(!evaluateLpcInverse(history.data(),history.size(),m,value)&&value==173,"overflowing stateless dot leaves output unchanged");
    m.valid=false;check(!evaluateLpcInverse(history.data(),history.size(),m,value)&&value==173,"invalid stateless model rejected");
}
void basis(){
    const auto x=input(2048);
    for(double alpha:{-.75,0.,.4,.8}){
        AllpassDelayBasis chain;std::array<double,25> values{};
        std::array<long double,24> previousInput{},previousOutput{};
        for(std::size_t n=0;n<x.size();++n){
            check(chain.process(x[n],alpha,values),"all-pass basis accepts finite sample");
            near(values[0],x[n],0,"basis zero is current input");
            long double upstream=x[n];
            for(std::size_t k=0;k<24;++k){
                // Independent direct-form-I all-pass with two explicit delays.
                const long double expected=-static_cast<long double>(alpha)*upstream+
                    previousInput[k]+static_cast<long double>(alpha)*previousOutput[k];
                previousInput[k]=upstream;previousOutput[k]=expected;upstream=expected;
                near(values[k+1],expected,3e-13,"all24 basis stages agree with independent DF1");
                if(alpha==0)near(values[k+1],n>k?x[n-k-1]:0.,0,"zero warp is exact ordinary delay");
            }
        }
        chain.reset();check(chain.process(.2,alpha,values),"reset basis accepts sample");
        long double expected=.2;
        for(std::size_t k=1;k<values.size();++k){expected*=-static_cast<long double>(alpha);near(values[k],expected,1e-15,"basis reset clears every state");}
    }
    AllpassDelayBasis chain,control;std::array<double,25> values{},reference{};
    for(double sample:x){check(chain.process(sample,.4,values)&&control.process(sample,.4,reference),"basis failure controls primed");}
    for(double alpha:{-1.,1.,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
        const auto before=values;check(!chain.process(.1,alpha,values)&&values==before,"invalid alpha preserves entire basis");
        check(chain.process(.2,.4,values)&&control.process(.2,.4,reference)&&values==reference,"basis state survives invalid alpha");
    }
    for(double sample:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){
        const auto before=values;check(!chain.process(sample,.4,values)&&values==before,"nonfinite input preserves entire basis");
        check(chain.process(.2,.4,values)&&control.process(.2,.4,reference)&&values==reference,"basis state survives nonfinite input");
    }
    chain.reset();control.reset();const double huge=std::numeric_limits<double>::max();
    check(chain.process(huge,0,values)&&control.process(huge,0,reference),"large finite basis update accepted");
    const auto before=values;check(!chain.process(-huge,.5,values)&&values==before,"overflow preserves entire basis");
    check(chain.process(0,0,values)&&control.process(0,0,reference)&&values==reference,"basis state survives intermediate overflow");
    values.fill(.1);auto m=model();double raw=0,generic=0;
    check(evaluateLpcInverse(values.data(),values.size(),m,raw)&&evaluateLpcBasis(values.data(),values.size(),m,generic)&&raw==generic,"generic basis evaluator retains inverse arithmetic");
    generic=173;check(!evaluateLpcBasis(nullptr,25,m,generic)&&generic==173,"generic evaluator retains transactional failures");
}
void basisAnalysis(){
    const auto x=input(2048);constexpr std::size_t stride=28;
    std::vector<double> rows(x.size()*stride,std::numeric_limits<double>::quiet_NaN());
    AllpassDelayBasis chain;std::array<double,25> values{};
    for(std::size_t n=0;n<x.size();++n){check(chain.process(x[n],0,values),"ordinary basis prepared");std::copy(values.begin(),values.end(),rows.begin()+n*stride);}
    const auto before=rows;
    for(std::size_t p:{1U,2U,8U,20U,24U}){
        LpcModel ordinary,supplied;
        check(analyzeLpc(x.data(),x.size(),p,1e-4,.9995,ordinary)&&analyzeLpcBasis(rows.data(),x.size(),stride,p,1e-4,.9995,supplied),"ordinary basis analysis succeeds");
        // The two correlation loops have different bounds/layouts and may
        // contract differently; compare mathematics, not compiler identities.
        for(std::size_t k=0;k<=p;++k)near(supplied.a[k],ordinary.a[k],1e-11,"zero-prehistory basis agrees with biased sample analysis");
        near(supplied.predictionError,ordinary.predictionError,1e-13,"zero-prehistory basis variance agrees with sample analysis");
    }
    check(std::memcmp(rows.data(),before.data(),rows.size()*sizeof(double))==0,"ordinary analysis leaves caller rows and NaN padding unchanged");
    // Fill independent DF1 warped rows; padding remains NaN and must be ignored.
    constexpr double alpha=.4;std::array<long double,24> pastInput{},pastOutput{};
    for(std::size_t n=0;n<x.size();++n){long double upstream=x[n];rows[n*stride]=x[n];for(std::size_t k=0;k<24;++k){const long double value=-static_cast<long double>(alpha)*upstream+pastInput[k]+static_cast<long double>(alpha)*pastOutput[k];pastInput[k]=upstream;pastOutput[k]=value;upstream=value;rows[n*stride+k+1]=static_cast<double>(value);}}
    const auto warpedBefore=rows;
    for(std::size_t p:{1U,2U,8U,20U,24U}){
        constexpr double load=.01;LpcModel actual;check(analyzeLpcBasis(rows.data(),x.size(),stride,p,load,.9995,actual),"warped supplied basis analysis succeeds");
        std::vector<long double> r(p+1);
        for(std::size_t n=0;n<x.size();++n)for(std::size_t k=0;k<=p;++k)r[k]+=static_cast<long double>(rows[n*stride])*rows[n*stride+k];
        for(auto& value:r)value/=x.size();
        r[0]*=1+static_cast<long double>(load);
        const auto expected=solve(r,p);long double variance=r[0];
        for(std::size_t k=1;k<=p;++k){near(actual.a[k],expected[k],3e-10,"warped moments agree with independent dense solve");variance+=expected[k]*r[k];}
        near(actual.predictionError,variance,2e-12,"warped variance agrees with dense equations");
    }
    // Explicit clipped one-stage witness, independent of any dense-solve claim.
    std::array<double,6> clipped{{1,2,1,2,1,2}};LpcModel out;
    check(analyzeLpcBasis(clipped.data(),3,2,1,0,.5,out),"basis reflection clipping succeeds");near(out.a[1],-.5,0,"basis reflection coefficient clipped");near(out.predictionError,.75,0,"basis clipped variance follows recursion");
    out=model();const auto saved=out;
    auto rejects=[&](const double* data,std::size_t count,std::size_t rowStride,std::size_t order,double load,double limit){check(!analyzeLpcBasis(data,count,rowStride,order,load,limit,out)&&same(out,saved),"invalid basis analysis is transactional");};
    rejects(nullptr,x.size(),stride,2,0,.9);rejects(rows.data(),2,stride,2,0,.9);
    rejects(rows.data(),x.size(),2,2,0,.9);rejects(rows.data(),x.size(),0,2,0,.9);
    rejects(rows.data(),x.size(),stride,0,0,.9);rejects(rows.data(),x.size(),stride,25,0,.9);
    rejects(rows.data(),x.size(),stride,2,-1,.9);rejects(rows.data(),x.size(),stride,2,0,1);
    rejects(rows.data(),x.size(),stride,2,0,0);rejects(rows.data(),x.size(),stride,2,std::numeric_limits<double>::quiet_NaN(),.9);
    rejects(rows.data(),x.size(),stride,2,0,std::numeric_limits<double>::quiet_NaN());
    rejects(rows.data(),std::numeric_limits<std::size_t>::max(),stride,2,0,.9);
    auto bad=rows;bad[3*stride+1]=std::numeric_limits<double>::infinity();rejects(bad.data(),x.size(),stride,2,0,.9);
    std::array<double,96> zeros{};rejects(zeros.data(),32,3,2,0,.9);
    zeros.fill(1e300);rejects(zeros.data(),32,3,2,0,.9);
    check(std::memcmp(rows.data(),warpedBefore.data(),rows.size()*sizeof(double))==0,"warped analysis leaves caller rows and NaN padding unchanged");
}
void basisReconstruction(){
    const auto x=input(5000);
    for(double alpha:{-.5,0.,.4,.8}){
        AllpassDelayBasis basis;WarpedAllPole synth;std::array<double,25> values{};auto m=model();
        for(std::size_t n=0;n<x.size();++n){if(n%137==0){m.order=m.order==2?1:2;m.a[1]=m.order==1?-.6:-1.2;}double residual=0,restored=0;
            check(basis.process(x[n],alpha,values)&&evaluateLpcBasis(values.data(),m.order+1,m,residual)&&synth.process(residual,m,alpha,restored),"matching warped basis inverse/synthesis succeeds");
            near(restored,x[n],4e-13,"matching warped basis reconstructs including model/order updates");
        }
        basis.reset();synth.reset();double residual=0,restored=0;
        check(basis.process(.2,alpha,values)&&evaluateLpcBasis(values.data(),m.order+1,m,residual)&&synth.process(residual,m,alpha,restored),"matching warped reset accepted");near(restored,.2,2e-15,"matching warped reset reconstructs");
    }
}
void allocation(){
    const auto x=input(512);LpcModel m;LpcInverse inverse;WarpedAllPole synth;AllpassDelayBasis basis;std::array<double,25> values{};std::array<double,512*25> rows{};
    for(std::size_t n=0;n<x.size();++n){check(basis.process(x[n],.4,values),"allocation fixture basis prepared");std::copy(values.begin(),values.end(),rows.begin()+n*25);}
    track=true;void* positive=::operator new(8);track=false;::operator delete(positive);check(allocations==1,"allocation hook positive control");allocations=0;
    double residual=0,out=0;bool ok=true;track=true;
    for(int n=0;n<1000;++n){if(n%64==0){ok=ok&&analyzeLpc(x.data(),x.size(),24,1e-5,.9995,m);ok=ok&&analyzeLpcBasis(rows.data(),x.size(),25,24,.01,.9995,m);}ok=ok&&inverse.process(x[n%x.size()],m,residual);ok=ok&&synth.process(residual,m,-1./3,out);ok=ok&&evaluateLpcInverse(x.data(),m.order+1,m,out);ok=ok&&basis.process(x[n%x.size()],.4,values);ok=ok&&evaluateLpcBasis(values.data(),m.order+1,m,out);if(n%333==0){inverse.reset();synth.reset();basis.reset();}}
    track=false;check(ok&&std::isfinite(out)&&allocations==0,"analysis/filter/reset allocate no memory");
}
}
#if defined(__GNUC__) || defined(__clang__)
#define LPC_NOINLINE __attribute__((noinline))
#else
#define LPC_NOINLINE
#endif
LPC_NOINLINE void* operator new(std::size_t n){if(track)++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
LPC_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
LPC_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
LPC_NOINLINE void operator delete[](void* p)noexcept{std::free(p);}
LPC_NOINLINE void operator delete(void* p,std::size_t)noexcept{std::free(p);}
LPC_NOINLINE void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
int main(){analysis();failures();warped();reconstruction();stateless();basis();basisAnalysis();basisReconstruction();allocation();std::puts("LPC source/filter contracts passed");}
