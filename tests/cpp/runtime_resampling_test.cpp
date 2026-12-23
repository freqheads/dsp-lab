// SPDX-License-Identifier: MIT
// Analytic bandlimited signals and ownership witnesses, independent of tap generation.
#include <dsp_lab/runtime_resampling.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <vector>
namespace {
using namespace dsp_lab::runtime;
bool track=false;std::size_t allocations=0;
void check(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
void near(double actual,double expected,double tolerance,const char* message){if(!std::isfinite(actual)||std::abs(actual-expected)>tolerance){std::fprintf(stderr,"FAIL: %s actual %.17g expected %.17g tolerance %.3g\n",message,actual,expected,tolerance);std::exit(1);}}
constexpr double pi=3.141592653589793238462643383279502884;
double signal(double position){return .3*std::sin(2*pi*37*position/2048+.23)+.2*std::cos(2*pi*337*position/2048-.4)+.1*std::sin(2*pi*631*position/2048+.8);}
void analytic(){
    std::array<double,2048> table{};for(std::size_t i=0;i<table.size();++i)table[i]=signal(static_cast<double>(i));
    const auto saved=table;WindowedSincReader<> reader;check(reader.prepare(1.,SincPhaseInterpolation::linear),"linear bank prepares");
    double maximum=0,squared=0,energy=0;
    for(int i=0;i<10000;++i){const double position=-10000.731+i*2.1719;double actual=0;check(reader.readPeriodic(table.data(),table.size(),position,actual),"periodic multisine read accepted");const double expected=signal(position),error=actual-expected;maximum=std::max(maximum,std::abs(error));squared+=error*error;energy+=expected*expected;}
    check(maximum<1e-4&&squared/energy<1e-8,"linear-phase bank interpolates analytic in-band multisine");
    std::printf("analytic multisine max %.9g relative RMS %.9g\n",maximum,std::sqrt(squared/energy));
    check(table==saved,"reads never modify source table");
    DelayLine<double> history(0);history.prepare(4096);for(int i=0;i<8192;++i)history.write(signal(i));
    double historyMaximum=0;
    for(int i=0;i<4000;++i){const double age=32.123+i*.997;double actual=0;check(reader.readHistory(history,4096,age,actual),"wrapped history multisine read accepted");historyMaximum=std::max(historyMaximum,std::abs(actual-signal(8192-age)));}
    check(historyMaximum<1e-4,"history orientation and support reconstruct analytic past");
    WindowedSincReader<> nearest;check(nearest.prepare(1.,SincPhaseInterpolation::nearest),"nearest bank prepares");
    double nearestMaximum=0;
    for(int i=0;i<1000;++i){const double position=.0317+i*1.337;double value=0;check(nearest.readPeriodic(table.data(),table.size(),position,value),"nearest read accepted");nearestMaximum=std::max(nearestMaximum,std::abs(value-signal(position)));}
    check(nearestMaximum<.001,"nearest phase policy has bounded analytic interpolation error");
    for(int i=0;i<1024;++i){const double position=101.+double(i)/1024;double a=0,b=0;check(reader.readPeriodic(table.data(),table.size(),position,a)&&nearest.readPeriodic(table.data(),table.size(),position,b)&&a==b,"phase policies agree at exact prepared phases");}
    // A shifted impulse is an independent index/origin and periodic-wrap witness.
    std::array<double,127> impulse{},shifted{};impulse[0]=1;shifted[19]=1;
    for(int i=-200;i<200;++i){const double position=i*.271;double a=0,b=0;check(reader.readPeriodic(impulse.data(),impulse.size(),position,a)&&reader.readPeriodic(shifted.data(),shifted.size(),position+19,b),"impulse reads accepted");near(a,b,2e-14,"periodic impulse shift covariance");}
    for(std::size_t i=0;i<impulse.size();++i){double value=0;check(reader.readPeriodic(impulse.data(),impulse.size(),double(i),value),"integer impulse accepted");near(value,i==0?1.:0.,1e-14,"full-band integer reads preserve impulse");}
}
void dcAndCutoff(){
    WindowedSincReader<> reader;std::array<double,2048> constant{};constant.fill(.37);
    for(double cutoff:{1.,.8,.5,.125})for(auto policy:{SincPhaseInterpolation::nearest,SincPhaseInterpolation::linear}){
        check(reader.prepare(cutoff,policy),"DC bank prepares");
        for(int i=0;i<1000;++i){double value=0;check(reader.readPeriodic(constant.data(),constant.size(),i*.07131-20,value),"DC periodic read accepted");near(value,.37,2e-15,"every interpolated phase preserves DC");}
        for(std::size_t size:{1U,2U,17U}){double value=0;check(reader.readPeriodic(constant.data(),size,-31.7,value),"small cyclic constant accepted");near(value,.37,2e-15,"short periodic tables retain DC with repeated indices");}
    }
    check(reader.prepare(.5,SincPhaseInterpolation::linear),"half-band bank prepares");
    std::array<double,2048> low{},high{};for(std::size_t i=0;i<low.size();++i){low[i]=std::sin(2*pi*205*i/2048);high[i]=std::sin(2*pi*717*i/2048);}
    double passError=0,stopMaximum=0;
    for(int i=0;i<2000;++i){const double position=i*.9173;double pass=0,stop=0;check(reader.readPeriodic(low.data(),low.size(),position,pass)&&reader.readPeriodic(high.data(),high.size(),position,stop),"cutoff probe reads accepted");passError=std::max(passError,std::abs(pass-std::sin(2*pi*205*position/2048)));stopMaximum=std::max(stopMaximum,std::abs(stop));}
    check(passError<.001&&stopMaximum<.001,"explicit half-band cutoff preserves pass tone and rejects stop tone");
    std::printf("half-band pass max error %.9g stop max %.9g\n",passError,stopMaximum);
    WindowedSincReader<float,16,64> floats;check(floats.prepare(1.,SincPhaseInterpolation::linear),"alternate float geometry prepares");
    std::array<float,7> source{};source.fill(.25F);float output=0;check(floats.readPeriodic(source.data(),source.size(),-.23,output)&&output==.25F,"float samples and alternate geometry work");
}
void wideband(){
    // Predeclared additional gate: relative RMS <=.01 through .45 cycles/sample.
    // .46 and .475 characterize the finite-support Nyquist transition only.
    WindowedSincReader<> reader;check(reader.prepare(1.,SincPhaseInterpolation::linear),"wideband bank prepares");
    constexpr std::size_t tableSize=10000,capacity=32768,written=65536;
    std::array<double,tableSize> table{};DelayLine<double> history(0);history.prepare(capacity);
    for(double frequency:{.40,.45,.46,.475}){
        for(std::size_t i=0;i<table.size();++i)table[i]=std::sin(2*pi*frequency*i+.17);
        history.reset();for(std::size_t i=0;i<written;++i)history.write(std::sin(2*pi*frequency*i+.17));
        double periodicError=0,periodicEnergy=0,historyError=0,historyEnergy=0;
        for(double fraction:{0.,.001,.1,.25,.5,.75,.999})for(std::size_t i=0;i<1000;++i){
            const double position=static_cast<double>(i)*37.-20000.+fraction;
            const double age=32.+static_cast<double>((i*31)%30000)+fraction;
            double periodic=0,past=0;check(reader.readPeriodic(table.data(),table.size(),position,periodic)&&reader.readHistory(history,capacity,age,past),"wideband support reads accepted");
            const double expectedPeriodic=std::sin(2*pi*frequency*position+.17),expectedPast=std::sin(2*pi*frequency*(written-age)+.17);
            periodicError+=(periodic-expectedPeriodic)*(periodic-expectedPeriodic);periodicEnergy+=expectedPeriodic*expectedPeriodic;
            historyError+=(past-expectedPast)*(past-expectedPast);historyEnergy+=expectedPast*expectedPast;
        }
        const double periodicRelative=std::sqrt(periodicError/periodicEnergy),historyRelative=std::sqrt(historyError/historyEnergy);
        check(std::isfinite(periodicRelative)&&std::isfinite(historyRelative),"Nyquist-transition characterization remains finite");
        if(frequency<=.45)check(periodicRelative<=.01&&historyRelative<=.01,"wideband interpolation relative RMS <=.01 through .45 cycles/sample");
        std::printf("wideband frequency %.3f periodic_relative_rms %.12g history_relative_rms %.12g acceptance %s\n",frequency,periodicRelative,historyRelative,frequency<=.45?"<=.01":"descriptive");
    }
}
void failures(){
    WindowedSincReader<> reader;DelayLine<double> history(0);history.prepare(128);for(int i=0;i<256;++i)history.write(.2);
    std::array<double,128> table{};table.fill(.2);double value=173;
    check(!reader.readPeriodic(table.data(),table.size(),.2,value)&&value==173,"unprepared periodic read transactional");
    check(!reader.readHistory(history,128,40.2,value)&&value==173,"unprepared history read transactional");
    check(reader.prepare(1.,SincPhaseInterpolation::linear),"failure control bank prepares");
    double before=0;check(reader.readPeriodic(table.data(),table.size(),40.2,before),"failure control read accepted");
    for(double cutoff:{0.,-1.,1.01,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){check(!reader.prepare(cutoff,SincPhaseInterpolation::linear),"invalid cutoff rejected");check(reader.readPeriodic(table.data(),table.size(),40.2,value)&&value==before,"failed preparation retains previous bank");}
    check(!reader.prepare(1.,static_cast<SincPhaseInterpolation>(99)),"invalid phase policy rejected");
    for(double age:{-1.,0.,31.999,95.,1e100,std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()}){value=173;check(!reader.readHistory(history,128,age,value)&&value==173,"future/stale/nonfinite history support rejected without clamping");}
    for(double age:{32.,32.0001,94.,94.9999}){check(reader.readHistory(history,128,age,value),"full history support boundary accepted");near(value,.2,1e-15,"boundary history DC preserved");}
    value=173;check(!reader.readHistory(history,65,32,value)&&value==173,"insufficient declared capacity rejected");
    check(!reader.readHistory(history,std::numeric_limits<std::size_t>::max(),40,value)&&value==173,"unrepresentable declared capacity rejected");
    check(!reader.readPeriodic(nullptr,128,40,value)&&value==173,"null table rejected");check(!reader.readPeriodic(table.data(),0,40,value)&&value==173,"empty table rejected");
    for(double position:{std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})check(!reader.readPeriodic(table.data(),128,position,value)&&value==173,"nonfinite periodic coordinate rejected");
    table[40]=std::numeric_limits<double>::quiet_NaN();check(!reader.readPeriodic(table.data(),128,40.2,value)&&value==173,"nonfinite active table sample rejected transactionally");
    history.write(std::numeric_limits<double>::quiet_NaN());check(!reader.readHistory(history,128,32,value)&&value==173,"nonfinite active history sample rejected transactionally");
    // Finite source values can still overflow an interpolated result.
    std::array<double,128> huge{};for(std::size_t i=0;i<huge.size();++i)huge[i]=(i%2?1.:-1.)*std::numeric_limits<double>::max();
    value=173;check(!reader.readPeriodic(huge.data(),huge.size(),40.5,value)&&value==173,"overflowing accumulation rejected transactionally");
}
template<class T> bool sameBits(T a,T b){return std::memcmp(&a,&b,sizeof(T))==0;}
template<class T> void integralWindows(){
    DelayLine<T> history(T(0));typename DelayLine<T>::IntegralWindow cursor;
    T output=T(173);check(!history.integralWindow(1,1,cursor)&&!cursor.readNext(output)&&output==T(173),"unprepared cursor preserves output");
    history.prepare(17);check(history.capacity()==17,"capacity reports prepared storage");
    const std::array<T,8> inputs={T(0),-T(0),T(.25),T(-.5),std::numeric_limits<T>::max(),std::numeric_limits<T>::infinity(),std::numeric_limits<T>::quiet_NaN(),std::numeric_limits<T>::denorm_min()};
    for(std::size_t n=0;n<40;++n){
        history.write(inputs[n%inputs.size()]);
        for(std::size_t first=1;first<=15;++first){
            const auto count=std::min<std::size_t>(4,16-first);
            check(history.integralWindow(first,count,cursor),"checked integral window accepts complete support");
            for(std::size_t k=0;k<count;++k){output=T(173);check(cursor.readNext(output)&&sameBits(output,history.read(T(first+k))),"integral cursor retains exact fractional-read arithmetic");}
            output=-T(0);check(!cursor.readNext(output)&&sameBits(output,-T(0)),"exhausted cursor preserves signed sentinel");
        }
    }
    check(history.integralWindow(1,1,cursor),"transaction control window");
    for(std::size_t first:{std::size_t(0),std::size_t(16),std::numeric_limits<std::size_t>::max()})check(!history.integralWindow(first,1,cursor),"invalid first age rejected");
    check(!history.integralWindow(1,0,cursor)&&!history.integralWindow(1,std::numeric_limits<std::size_t>::max(),cursor),"invalid count rejected without overflow");
    check(cursor.readNext(output)&&sameBits(output,history.read(T(1))),"failed setup preserves old cursor");
    history.reset();history.write(std::numeric_limits<T>::infinity());
    check(history.integralWindow(1,1,cursor)&&cursor.readNext(output)&&std::isnan(output),"integer window does not silently replace legacy nonfinite arithmetic with raw sample");
    history.reset();for(int n=0;n<34;++n)history.write(T(.2));
    WindowedSincReader<T,4,8> reader;check(reader.prepare(1.,SincPhaseInterpolation::linear),"small bank for capacity fallback");
    T fast=T(173),fallback=T(173);
    const bool a=reader.readHistory(history,17,3.125,fast),b=reader.readHistory(history,18,3.125,fallback);
    check(a&&b&&sameBits(fast,fallback),"mismatched declared capacity keeps equivalent legacy fallback");
}
void allocation(){
    WindowedSincReader<> reader;DelayLine<double> history(0);history.prepare(256);for(int i=0;i<512;++i)history.write(.2);std::array<double,256> table{};table.fill(.2);
    track=true;void* positive=::operator new(8);track=false;::operator delete(positive);check(allocations==1,"allocation hook positive control");allocations=0;
    bool ok=true;double value=0;track=true;ok=reader.prepare(1.,SincPhaseInterpolation::linear);
    for(int i=0;i<1000;++i)ok=ok&&reader.readPeriodic(table.data(),table.size(),i*.137,value)&&reader.readHistory(history,256,40.123,value);
    track=false;check(ok&&allocations==0,"prepare and reads allocate no memory");
}
}
#if defined(__GNUC__) || defined(__clang__)
#define SINC_NOINLINE __attribute__((noinline))
#else
#define SINC_NOINLINE
#endif
SINC_NOINLINE void* operator new(std::size_t n){if(track)++allocations;if(void* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
SINC_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
SINC_NOINLINE void operator delete(void* p)noexcept{std::free(p);}
SINC_NOINLINE void operator delete[](void* p)noexcept{std::free(p);}
SINC_NOINLINE void operator delete(void* p,std::size_t)noexcept{std::free(p);}
SINC_NOINLINE void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
int main(){analytic();dcAndCutoff();wideband();failures();integralWindows<float>();integralWindows<double>();allocation();std::puts("Windowed sinc reader contracts passed");}
