#define DSP_LAB_PROFILE_TEST 1
#include <dsp_lab/runtime_profile.hpp>
#include <atomic>
#include <thread>
#include <cstdlib>
#include <new>
#include <iostream>
#include <stdexcept>
namespace {
thread_local bool inAudio=false;
std::atomic<unsigned> audioNews{0},audioDeletes{0};
void check(bool x,const char* message){if(!x)throw std::runtime_error(message);}
struct FakeClock {
    static dsp_lab::profile::Stamp stamp;
    static dsp_lab::profile::Stamp now()noexcept{return stamp;}
    static dsp_lab::profile::Stamp processNow()noexcept{return stamp;}
};
dsp_lab::profile::Stamp FakeClock::stamp{1000000000ull,1000000ull,true,true};
}
#if defined(__GNUC__) || defined(__clang__)
#define PROFILE_NOINLINE __attribute__((noinline))
#else
#define PROFILE_NOINLINE
#endif
PROFILE_NOINLINE void* operator new(std::size_t n){if(inAudio)++audioNews;if(void*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
PROFILE_NOINLINE void* operator new[](std::size_t n){return ::operator new(n);}
PROFILE_NOINLINE void operator delete(void*p)noexcept{if(p&&inAudio)++audioDeletes;std::free(p);}
PROFILE_NOINLINE void operator delete[](void*p)noexcept{::operator delete(p);}
PROFILE_NOINLINE void operator delete(void*p,std::size_t)noexcept{::operator delete(p);}
PROFILE_NOINLINE void operator delete[](void*p,std::size_t)noexcept{::operator delete(p);}
int main(int argc,char**argv){try{
    using namespace dsp_lab::profile;using Probe=Session<3,1,4,FakeClock>;
    check(argc==2,"need owned scratch directory");Probe p;Probe::Config config;
    config.directory=argv[1];config.buildTag="test-clock";config.reportIntervalNs=1;config.retainedWindows=2;
    config.contextNames={{"audio","worker","service"}};config.settingNames={{"value"}};config.serviceContext=2;
    p.configure(config);
    {inAudio=true;auto a=p.audio(64,48000);a.context(0,{{7.}});
     FakeClock::stamp.wall+=100;FakeClock::stamp.cpu+=10;a.beginCore();
     FakeClock::stamp.wall+=1000;FakeClock::stamp.cpu+=200;a.endCore();
     FakeClock::stamp.wall+=4998900;FakeClock::stamp.cpu+=79790;a.finish();inAudio=false;}
    p.drain();const auto& first=p.stats(Role::audioCallback,0);
    check(first.samples==1&&first.cpuNs==80000&&first.wallNs==5000000,"callback clocks mixed or span wrong");
    check(first.wallOverruns==1&&first.cpuOverruns==0,"scheduling stall counted as CPU work");
    check(p.stats(Role::dspCore,0).cpuNs==200,"nested core span wrong");
    check(std::abs(first.maxCpuPercent-6.)<1e-10,"frame-budget percentage wrong");
    {auto a=p.audio(256,48000);a.context(0,{{8.}});FakeClock::stamp.wall+=1000;FakeClock::stamp.cpu+=160000;}
    p.drain();check(std::abs(100.*double(first.cpuNs)/first.cpuBudgetNs-3.6)<1e-10,"variable-frame average is not time weighted");
    {auto w=p.worker(Role::analyzerUpdate,1);FakeClock::stamp.wall+=500;FakeClock::stamp.cpu+=100;w.finish(2);}
    check(p.stats(Role::analyzerUpdate,1).events==2,"event count lost");
    for(unsigned i=0;i<6;++i){auto a=p.audio(128,48000);a.context(0,{{double(i)}});}
    check(p.droppedRecords()==2,"full queue did not drop without waiting");p.drain();
    const auto before=p.stats(Role::audioCallback,0).samples;p.testEmptyIndices(0xfffffffeu);
    for(unsigned i=0;i<4;++i){auto a=p.audio(128,48000);a.context(0,{{double(i)}});}
    p.drain();check(p.stats(Role::audioCallback,0).samples==before+4,"queue wrap lost accepted samples");
    {auto a=p.audio(128,48000);a.context(99,{{0.}});}check(p.invalidRecords()==1,"invalid context not rejected");
    const auto count=p.stats(Role::audioCallback,0).samples;{auto a=p.audio(0,48000);}p.drain();
    check(p.stats(Role::audioCallback,0).samples==count,"empty callback recorded");
    for(unsigned i=0;i<5;++i){FakeClock::stamp.wall+=1000;p.externalCounter(0,i);p.service(true);}
    unsigned files=0;for(const auto& f:std::filesystem::directory_iterator(argv[1]))if(f.path().extension()==".json")++files;
    check(files==3,"report rotation is not bounded");
    check(p.json().find("\"overhead_subtracted\":false")!=std::string::npos,"raw timing policy missing");
    Probe missing;FakeClock::stamp.cpuValid=false;{auto a=missing.audio(128,48000);FakeClock::stamp.wall+=100;}missing.drain();
    check(missing.stats(Role::audioCallback,0).cpuSamples==0,"unavailable CPU clock fabricated measurements");
    check(missing.json().find("\"cpu_percent_audio_budget\":null")!=std::string::npos,"unavailable clock was rendered as zero CPU");FakeClock::stamp.cpuValid=true;
    Probe failed;auto bad=config;bad.directory=std::filesystem::path(argv[1])/"not-a-directory";
    {std::ofstream file(bad.directory);file<<"owned test file";}
    failed.configure(bad);failed.service(true);
    check(failed.json().find("\"report_errors\":1")!=std::string::npos,"IO failure not counted");
    std::filesystem::remove(bad.directory);
    bool repeated=false;try{p.configure(config);}catch(const std::logic_error&){repeated=true;}
    check(repeated,"reconfiguration was allowed");
    using Concurrent=Session<3,1,64>;Concurrent live;std::atomic<bool> done{false};constexpr unsigned total=20000;
    std::thread producer([&]{for(unsigned i=0;i<total;++i){inAudio=true;{auto a=live.audio(128,48000);a.beginCore();a.endCore();a.context(i%2,{{double(i)}});}inAudio=false;}done.store(true,std::memory_order_release);});
    while(!done.load(std::memory_order_acquire)){live.drain();std::this_thread::yield();}producer.join();live.drain();
    const auto accepted=live.stats(Role::audioCallback,0).samples+live.stats(Role::audioCallback,1).samples;
    check(accepted+live.droppedRecords()==total,"concurrent telemetry lost uncounted samples");
    check(audioNews.load()==0&&audioDeletes.load()==0,"audio instrumentation allocated or freed memory");
    std::cout<<"profile clocks, budgets, rotation, failures, wrap and SPSC pass; audio allocations/deletes 0/0; queue bytes "<<Concurrent::queueBytes()<<'\n';
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
