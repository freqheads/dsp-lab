// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <stdexcept>
#include <utility>
#include <sstream>
#include <string>
#include <time.h>

namespace dsp_lab::profile {
struct Stamp {std::uint64_t wall=0,cpu=0;bool wallValid=false,cpuValid=false;};
struct Span {std::uint64_t wall=0,cpu=0;bool wallValid=false,cpuValid=false;};
inline Span between(Stamp begin,Stamp end) noexcept {
    Span s;s.wallValid=begin.wallValid&&end.wallValid&&end.wall>=begin.wall;
    s.cpuValid=begin.cpuValid&&end.cpuValid&&end.cpu>=begin.cpu;
    if(s.wallValid)s.wall=end.wall-begin.wall;
    if(s.cpuValid)s.cpu=end.cpu-begin.cpu;
    return s;
}
// Diagnostic clock reads can enter the OS. They are not a hard-RT primitive.
struct ThreadClock {
    static Stamp now() noexcept {
        Stamp s;
#if defined(__unix__) || defined(__APPLE__)
        timespec t{};
        s.wallValid=::clock_gettime(CLOCK_MONOTONIC,&t)==0;
        if(s.wallValid)s.wall=std::uint64_t(t.tv_sec)*1000000000ull+std::uint64_t(t.tv_nsec);
#if defined(CLOCK_THREAD_CPUTIME_ID)
        s.cpuValid=::clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0;
        if(s.cpuValid)s.cpu=std::uint64_t(t.tv_sec)*1000000000ull+std::uint64_t(t.tv_nsec);
#endif
#else
        s.wall=std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
        s.wallValid=true;
#endif
        return s;
    }
    // Worker-only whole-process sample; includes all code in the host process.
    static Stamp processNow() noexcept {
        Stamp s;
#if defined(__unix__) || defined(__APPLE__)
        timespec t{};s.wallValid=::clock_gettime(CLOCK_MONOTONIC,&t)==0;
        if(s.wallValid)s.wall=std::uint64_t(t.tv_sec)*1000000000ull+std::uint64_t(t.tv_nsec);
#if defined(CLOCK_PROCESS_CPUTIME_ID)
        s.cpuValid=::clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)==0;
        if(s.cpuValid)s.cpu=std::uint64_t(t.tv_sec)*1000000000ull+std::uint64_t(t.tv_nsec);
#endif
#else
        s=now();s.cpu=0;s.cpuValid=false;
#endif
        return s;
    }
};
enum class Role:unsigned {audioCallback,dspCore,uiWorker,analyzerUpdate,profilerService,count};
inline const char* roleName(Role role) noexcept {
    switch(role){case Role::audioCallback:return "audio_callback";case Role::dspCore:return "dsp_core";
    case Role::uiWorker:return "ui_worker";case Role::analyzerUpdate:return "analyzer_update";
    case Role::profilerService:return "profiler_service";default:return "invalid";}
}
inline void jsonString(std::ostream& out,const std::string& value) {
    constexpr char hex[]="0123456789abcdef";out<<'"';
    for(unsigned char c:value){if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u00"<<hex[c>>4]<<hex[c&15];else out<<char(c);}
    out<<'"';
}
inline void jsonNumber(std::ostream& out,double value,bool valid=true) {
    if(valid&&std::isfinite(value))out<<value;else out<<"null";
}
// One audio producer; one serialized worker owns draining, statistics and IO.
// Reset/destruction require both actors quiescent. No audio actor may call
// configure/service/finish/json/stats. Records are bounded and never retried.
template<std::size_t Contexts,std::size_t Settings,std::size_t Capacity=1024,class Clock=ThreadClock>
class Session {
    static_assert(Contexts>0&&Settings>0);
    static_assert(Capacity>1&&(Capacity&(Capacity-1))==0&&Capacity<(1ull<<31));
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
public:
    // Worker-only diagnostic sidecar size, INCLUDING its terminating newline.
    static constexpr std::size_t maximumSidecarBytes=1024*1024;
    using Values=std::array<double,Settings>;
    struct Config {
        std::filesystem::path directory;
        std::string buildTag="profile";
        std::array<std::string,Contexts> contextNames{};
        std::array<std::string,Settings> settingNames{};
        std::array<std::string,3> counterNames{{"counter0","counter1","counter2"}};
        std::uint64_t reportIntervalNs=5000000000ull;
        unsigned retainedWindows=64,serviceContext=0;
    };
    struct Statistics {
        std::uint64_t samples=0,cpuSamples=0,wallSamples=0,frames=0,cpuNs=0,wallNs=0;
        std::uint64_t maxCpuNs=0,maxWallNs=0,wallOverruns=0,cpuOverruns=0,events=0;
        double cpuBudgetNs=0,wallBudgetNs=0,maxCpuPercent=0,maxWallPercent=0;
        std::uint32_t minFrames=0,maxFrames=0,minRate=0,maxRate=0;
        Values lastSettings{};
        void add(Span span,std::uint32_t n,std::uint32_t rate,const Values& settings,std::uint64_t count=0) noexcept {
            ++samples;frames+=n;events+=count;lastSettings=settings;
            const double budget=n&&rate?double(n)*1e9/double(rate):0.;
            if(n){if(!minFrames||n<minFrames)minFrames=n;maxFrames=std::max(maxFrames,n);}
            if(rate){if(!minRate||rate<minRate)minRate=rate;maxRate=std::max(maxRate,rate);}
            if(span.cpuValid){++cpuSamples;cpuNs+=span.cpu;maxCpuNs=std::max(maxCpuNs,span.cpu);
                cpuBudgetNs+=budget;if(budget>0){maxCpuPercent=std::max(maxCpuPercent,100.*double(span.cpu)/budget);cpuOverruns+=double(span.cpu)>budget;}}
            if(span.wallValid){++wallSamples;wallNs+=span.wall;maxWallNs=std::max(maxWallNs,span.wall);
                wallBudgetNs+=budget;if(budget>0){maxWallPercent=std::max(maxWallPercent,100.*double(span.wall)/budget);wallOverruns+=double(span.wall)>budget;}}
        }
    };
private:
    struct Record {Span callback,core;Values settings{};std::uint32_t frames=0,rate=0,context=0;bool hasCore=false;};
    using Rows=std::array<std::array<Statistics,Contexts>,std::size_t(Role::count)>;
    std::array<Record,Capacity> queue{};
    alignas(64) std::atomic<std::uint32_t> writeIndex{0};
    alignas(64) std::atomic<std::uint32_t> readIndex{0};
    std::atomic<std::uint32_t> dropped{0},invalid{0};
    Rows cumulative{},window{};
    Config config{};
    Stamp started=Clock::now(),windowStarted=started,lastReport=started;
    Stamp processStarted=Clock::processNow(),processWindowStarted=processStarted;
    std::array<std::uint64_t,3> counters{},previousCounters{};
    std::string sessionId;
    std::uint64_t reports=0,reportErrors=0;
    double calibrationCpu=0,calibrationWall=0;
    bool calibrationCpuValid=false,calibrationWallValid=false,configured=false;
    void enqueue(const Record& record) noexcept {
        if(record.context>=Contexts){invalid.fetch_add(1,std::memory_order_relaxed);return;}
        const auto w=writeIndex.load(std::memory_order_relaxed),r=readIndex.load(std::memory_order_acquire);
        if(std::uint32_t(w-r)>=Capacity){dropped.fetch_add(1,std::memory_order_relaxed);return;}
        queue[w&(Capacity-1)]=record;writeIndex.store(w+1,std::memory_order_release);
    }
    void add(Role role,unsigned context,Span span,std::uint32_t frames,std::uint32_t rate,const Values& values,std::uint64_t events=0) noexcept {
        if(context>=Contexts||unsigned(role)>=unsigned(Role::count)){invalid.fetch_add(1,std::memory_order_relaxed);return;}
        cumulative[unsigned(role)][context].add(span,frames,rate,values,events);
        window[unsigned(role)][context].add(span,frames,rate,values,events);
    }
    void writeStatistics(std::ostream& out,const Rows& rows,double elapsedNs) const {
        bool first=true;out<<'[';
        for(unsigned role=0;role<unsigned(Role::count);++role) {
          for(unsigned context=0;context<Contexts;++context){
            const auto& s=rows[role][context];if(!s.samples)continue;if(!first)out<<',';first=false;
            out<<"{\"role\":";jsonString(out,roleName(Role(role)));out<<",\"context_id\":"<<context<<",\"context\":";
            jsonString(out,config.contextNames[context]);
            out<<",\"samples\":"<<s.samples<<",\"cpu_valid_samples\":"<<s.cpuSamples<<",\"wall_valid_samples\":"<<s.wallSamples;
            out<<",\"cpu_clock_failures\":"<<s.samples-s.cpuSamples<<",\"wall_clock_failures\":"<<s.samples-s.wallSamples;
            out<<",\"frames\":"<<s.frames<<",\"frames_min\":"<<s.minFrames<<",\"frames_max\":"<<s.maxFrames;
            out<<",\"sample_rate_min\":"<<s.minRate<<",\"sample_rate_max\":"<<s.maxRate;
            out<<",\"cpu_mean_us\":";jsonNumber(out,double(s.cpuNs)/1000./double(s.cpuSamples?s.cpuSamples:1),s.cpuSamples>0);
            out<<",\"cpu_max_us\":";jsonNumber(out,double(s.maxCpuNs)/1000.,s.cpuSamples>0);
            out<<",\"wall_mean_us\":";jsonNumber(out,double(s.wallNs)/1000./double(s.wallSamples?s.wallSamples:1),s.wallSamples>0);
            out<<",\"wall_max_us\":";jsonNumber(out,double(s.maxWallNs)/1000.,s.wallSamples>0);
            out<<",\"cpu_percent_audio_budget\":";jsonNumber(out,100.*double(s.cpuNs)/(s.cpuBudgetNs>0?s.cpuBudgetNs:1),s.cpuBudgetNs>0);
            out<<",\"wall_percent_audio_budget\":";jsonNumber(out,100.*double(s.wallNs)/(s.wallBudgetNs>0?s.wallBudgetNs:1),s.wallBudgetNs>0);
            out<<",\"cpu_peak_percent_audio_budget\":";jsonNumber(out,s.maxCpuPercent,s.cpuBudgetNs>0);
            out<<",\"wall_peak_percent_audio_budget\":";jsonNumber(out,s.maxWallPercent,s.wallBudgetNs>0);
            out<<",\"cpu_percent_one_core_over_interval\":";jsonNumber(out,100.*double(s.cpuNs)/(elapsedNs>0?elapsedNs:1),elapsedNs>0&&s.cpuSamples>0);
            out<<",\"wall_deadline_overruns\":"<<s.wallOverruns<<",\"cpu_budget_overruns\":"<<s.cpuOverruns<<",\"events\":"<<s.events;
            if(role==unsigned(Role::audioCallback)||role==unsigned(Role::dspCore)){
                out<<",\"settings_last_seen\":{";
                for(unsigned i=0;i<Settings;++i){if(i)out<<',';jsonString(out,config.settingNames[i]);out<<':';jsonNumber(out,s.lastSettings[i]);}out<<'}';
            }
            out<<'}';
          }
        }
        out<<']';
    }
    void atomicWrite(const std::filesystem::path& path,const std::string& text) {
        auto temporary=path;temporary+=".tmp";
        {std::ofstream out(temporary,std::ios::binary|std::ios::trunc);if(!out)throw std::runtime_error("profile open failed");
         out.write(text.data(),std::streamsize(text.size()));out.close();if(!out)throw std::runtime_error("profile write failed");}
        std::error_code error;std::filesystem::rename(temporary,path,error);
        if(error){std::filesystem::remove(temporary);throw std::runtime_error("profile rename failed");}
    }
    void report(bool final) noexcept {
        if(!configured)return;
        const auto cutoff=Clock::now(),processCutoff=Clock::processNow();
        try {
            std::filesystem::create_directories(config.directory);
            if(config.retainedWindows){const auto path=config.directory/(sessionId+"-window-"+std::to_string(reports%config.retainedWindows)+".json");atomicWrite(path,snapshot(true,final,cutoff,processCutoff));}
            atomicWrite(config.directory/(sessionId+"-summary.json"),snapshot(false,final,cutoff,processCutoff));
            ++reports;window={};windowStarted=cutoff;processWindowStarted=processCutoff;previousCounters=counters;
        }catch(...){++reportErrors;}
        lastReport=cutoff;
    }
public:
    class AudioScope {
        Session& owner;Stamp start{},coreStart{};Record record{};bool active=false,coreStarted=false;
    public:
        AudioScope(Session& session,std::uint32_t frames,std::uint32_t rate) noexcept:owner(session){
            active=frames>0&&rate>0;record.frames=frames;record.rate=rate;if(active)start=Clock::now();
        }
        AudioScope(const AudioScope&)=delete;AudioScope& operator=(const AudioScope&)=delete;
        ~AudioScope() noexcept {finish();}
        void beginCore() noexcept {if(active){coreStart=Clock::now();coreStarted=true;}}
        void endCore() noexcept {if(active&&coreStarted){record.core=between(coreStart,Clock::now());record.hasCore=true;coreStarted=false;}}
        void context(unsigned id,const Values& settings) noexcept {record.context=id;record.settings=settings;}
        void finish() noexcept {if(active){record.callback=between(start,Clock::now());owner.enqueue(record);active=false;}}
    };
    class WorkerScope {
        Session& owner;Role role;unsigned context;Stamp start=Clock::now();bool active=true;
    public:
        WorkerScope(Session& session,Role r,unsigned c) noexcept:owner(session),role(r),context(c){}
        WorkerScope(const WorkerScope&)=delete;WorkerScope& operator=(const WorkerScope&)=delete;
        ~WorkerScope() noexcept {finish();}
        void finish(std::uint64_t events=0) noexcept {if(active){owner.add(role,context,between(start,Clock::now()),0,0,Values{},events);active=false;}}
    };
    Session() noexcept=default;
    Session(const Session&)=delete;Session& operator=(const Session&)=delete;
    AudioScope audio(std::uint32_t frames,std::uint32_t rate) noexcept {return AudioScope(*this,frames,rate);}
    WorkerScope worker(Role role,unsigned context) noexcept {return WorkerScope(*this,role,context);}
    // Worker only. No files are touched until service/finish; labels own copies.
    void configure(Config value) {
        if(configured)throw std::logic_error("profile already configured");
        if(value.directory.empty()||value.buildTag.empty()||value.buildTag.size()>64||!value.reportIntervalNs||value.retainedWindows>1024||value.serviceContext>=Contexts)
            throw std::invalid_argument("invalid profile configuration");
        for(unsigned char c:value.buildTag)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'))
            throw std::invalid_argument("invalid profile tag");
        config=std::move(value);
        static std::atomic<std::uint32_t> serial{0};
        const auto epoch=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        sessionId=config.buildTag+"-"+std::to_string(epoch)+"-"+std::to_string(serial.fetch_add(1));
        std::uint64_t cpu=0,wall=0;unsigned nc=0,nw=0;
        for(unsigned i=0;i<128;++i){const auto a=Clock::now(),b=Clock::now();const auto d=between(a,b);if(d.cpuValid){cpu+=d.cpu;++nc;}if(d.wallValid){wall+=d.wall;++nw;}}
        calibrationCpuValid=nc>0;calibrationWallValid=nw>0;
        calibrationCpu=double(cpu)/double(nc?nc:1);calibrationWall=double(wall)/double(nw?nw:1);configured=true;
    }
    void externalCounter(unsigned index,std::uint64_t value) noexcept {if(index<counters.size())counters[index]=value;}
    void drain() noexcept {
        auto r=readIndex.load(std::memory_order_relaxed);const auto w=writeIndex.load(std::memory_order_acquire);
        while(r!=w){const auto& sample=queue[r&(Capacity-1)];
            add(Role::audioCallback,sample.context,sample.callback,sample.frames,sample.rate,sample.settings);
            if(sample.hasCore) {
                add(Role::dspCore,sample.context,sample.core,sample.frames,sample.rate,sample.settings);
            }
            ++r;
        }readIndex.store(r,std::memory_order_release);
    }
    void service(bool final=false) noexcept {
        const auto begin=Clock::now();drain();const auto elapsed=between(lastReport,Clock::now());
        if(final||(elapsed.wallValid&&elapsed.wall>=config.reportIntervalNs))report(final);
        add(Role::profilerService,config.serviceContext,between(begin,Clock::now()),0,0,Values{});
    }
    void finish() noexcept {service(true);}
    // Serialized worker only. Empty before configure; reference lives with the
    // Session. Neither these queries nor sidecar writing belong on audio.
    const std::string& sessionIdentifier() const noexcept {return sessionId;}
    std::uint64_t reportErrorCount() const noexcept {return reportErrors;}
    // One fixed per-session sidecar is overwritten atomically on the worker.
    // Caller supplies ONE finite serialized JSON object without a terminating
    // newline. This writer does not parse/validate JSON; it enforces only the
    // nonempty byte bound and adds '\n'. *.jsonl leaves existing *.json report
    // readers unchanged. Failure (including before configure) returns false
    // and increments the existing report-error count; no clock/queue is added.
    bool writeSidecarJson(const std::string& text) noexcept {
        if(!configured||text.empty()||text.size()>=maximumSidecarBytes){++reportErrors;return false;}
        try {
            std::filesystem::create_directories(config.directory);
            auto body=text;body.push_back('\n');
            atomicWrite(config.directory/(sessionId+"-metadata.jsonl"),body);
            return true;
        }catch(...){++reportErrors;return false;}
    }
    const Statistics& stats(Role role,unsigned context) const noexcept {return cumulative[unsigned(role)][context];}
    std::uint32_t droppedRecords() const noexcept {return dropped.load(std::memory_order_relaxed);}
    std::uint32_t invalidRecords() const noexcept {return invalid.load(std::memory_order_relaxed);}
    static constexpr std::size_t queueBytes() noexcept {return sizeof(Record)*Capacity;}
private:
    std::string snapshot(bool recent,bool final,Stamp cutoff,Stamp processCutoff) const {
        const auto elapsed=between(recent?windowStarted:started,cutoff);
        const auto processSpan=between(recent?processWindowStarted:processStarted,processCutoff);
        std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(17);
        out<<"{\"schema\":1,\"kind\":";jsonString(out,recent?"window":"summary");
        out<<",\"build_tag\":";jsonString(out,config.buildTag);out<<",\"session_id\":";jsonString(out,sessionId);
        out<<",\"sequence\":"<<reports<<",\"final\":"<<(final?"true":"false");
        out<<",\"interval_wall_seconds\":";jsonNumber(out,double(elapsed.wall)/1e9,elapsed.wallValid);
        out<<",\"process_cpu_percent_one_core_over_interval\":";
        jsonNumber(out,100.*double(processSpan.cpu)/double(processSpan.wall?processSpan.wall:1),processSpan.cpuValid&&processSpan.wallValid&&processSpan.wall>0);
        out<<",\"context_count\":"<<Contexts;
        out<<",\"audio_records_dropped\":"<<droppedRecords()<<",\"invalid_context_records\":"<<invalidRecords();
        out<<",\"report_errors\":"<<reportErrors<<",\"queue_capacity\":"<<Capacity<<",\"queue_bytes\":"<<queueBytes()<<",\"session_bytes\":"<<sizeof(Session);
        out<<",\"retained_windows\":"<<config.retainedWindows<<",\"clock_reads_per_callback_only\":4,\"clock_reads_per_callback_with_core\":8,\"overhead_subtracted\":false";
        out<<",\"empty_scope_cpu_ns_mean\":";jsonNumber(out,calibrationCpu,calibrationCpuValid);
        out<<",\"empty_scope_wall_ns_mean\":";jsonNumber(out,calibrationWall,calibrationWallValid);
        out<<",\"self_reporting_tail_excluded\":true,\"external_counters\":{";
        for(unsigned i=0;i<counters.size();++i){if(i)out<<',';jsonString(out,config.counterNames[i]);out<<':'<<counters[i];}out<<"},\"external_counter_deltas\":{";
        for(unsigned i=0;i<counters.size();++i){if(i)out<<',';jsonString(out,config.counterNames[i]);out<<':'<<(counters[i]>=previousCounters[i]?counters[i]-previousCounters[i]:0);}
        out<<"},\"rows\":";writeStatistics(out,recent?window:cumulative,elapsed.wallValid?double(elapsed.wall):0.);out<<'}';return out.str();
    }
public:
    std::string json(bool recent=false,bool final=false) const {return snapshot(recent,final,Clock::now(),Clock::processNow());}
#if defined(DSP_LAB_PROFILE_TEST)
    void testEmptyIndices(std::uint32_t index) noexcept {writeIndex.store(index);readIndex.store(index);}
#endif
};
} // namespace dsp_lab::profile
