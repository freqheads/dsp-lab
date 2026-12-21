#pragma once
// Optional adapter: callers supply and link upstream dsp56kEmu. No device data.
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/debuggerinterface.h"
#include "dsp56kEmu/jit.h"
#include "dsp56kEmu/jitconfig.h"
#include <cstdint>
#include <ostream>
#include <stdexcept>
#include <vector>
#include <utility>

namespace dsp_lab {
struct Dsp56300MemorySpan {
    dsp56k::EMemArea area;
    std::uint32_t address;
    std::uint32_t count;
    // Optional register-relative base; address is then an unsigned offset.
    bool relative = false;
    dsp56k::EReg reg = dsp56k::Reg_R0;
};
// Optional caller-owned context sampled on the DSP's debugger callback thread.
// sample must be nonblocking, allocation-free and read-only with respect to DSP
// execution. A null context is valid for a stateless sampler. The function and
// any referenced state must outlive every callback; no ownership is transferred.
struct Dsp56300ContextSampler {
    const void* context = nullptr;
    std::uint64_t (*sample)(const void*) noexcept = nullptr;
};
struct Dsp56300CaptureSpec {
    std::uint32_t pc = 0;
    // Same record layout at every site; observed_pc, not callback index,
    // identifies the executed position. One debugger preserves event order.
    std::vector<std::uint32_t> additional_nop_sites;
    std::size_t capacity = 64;
    bool capture_execution_counters = false;
    // Default leaves JIT policy unchanged. Optional local request is not timing proof.
    bool request_precision = false;
    // Half-open block-start range. Empty means global single-instruction policy.
    std::uint32_t precision_begin = 0, precision_end = 0;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> precision_ranges;
    std::vector<dsp56k::EReg> registers24;
    std::vector<dsp56k::EReg> registers56;
    std::vector<Dsp56300MemorySpan> memory;
    // Values retain this order. Units/epochs and cross-thread synchronization
    // belong to the caller; the capture assigns no physical-clock semantics.
    std::vector<Dsp56300ContextSampler> context_samplers;
};

// Configuration mutation requires an embedding-backend-safe setup boundary.
// Never clear/restore JIT caches from an active generated-code stack.
// The capture must outlive its DSP, or be detached while the DSP is fully stopped.
// DEBUG replaces a verified NOP; this is an instrumented execution variant,
// never an assertion of unchanged firmware or golden audio.
class Dsp56300Capture : public dsp56k::DebuggerInterface {
public:
    Dsp56300Capture(const Dsp56300Capture&) = delete;
    Dsp56300Capture& operator=(const Dsp56300Capture&) = delete;
    Dsp56300Capture(Dsp56300Capture&&) = delete;
    Dsp56300Capture& operator=(Dsp56300Capture&&) = delete;
    struct Record {
        std::uint32_t observed_pc = 0;
        std::uint64_t instruction_counter = 0, cycles = 0;
        std::vector<std::uint32_t> registers24, addresses, words;
        std::vector<std::uint64_t> registers56;
        std::vector<std::uint64_t> context_values;
    };
    Dsp56300Capture(dsp56k::DSP& dsp, dsp56k::Memory& memory, Dsp56300CaptureSpec spec)
        : DebuggerInterface(dsp), memory_(memory), spec_(std::move(spec)), records_(spec_.capacity) {
        if (!spec_.capacity || spec_.pc > 0xffffff || spec_.precision_end>0x1000000u ||
            spec_.precision_begin>spec_.precision_end) throw std::invalid_argument("capture bounds");
        sites_.push_back(spec_.pc);
        for (auto pc : spec_.additional_nop_sites) {
            if (pc > 0xffffff) throw std::invalid_argument("capture site bounds");
            for (auto existing : sites_)
                if (existing == pc) throw std::invalid_argument("duplicate capture site");
            sites_.push_back(pc);
        }
        for (const auto& range : spec_.precision_ranges)
            if (range.first >= range.second || range.second > 0x1000000u)
                throw std::invalid_argument("precision range bounds");
        for (const auto& sampler : spec_.context_samplers)
            if (!sampler.sample) throw std::invalid_argument("null context sampler");
        std::size_t words=0;
        for (const auto& span:spec_.memory) {
            if (span.address>0xffffff || span.count>0x1000000u ||
                (!span.relative && span.count>0x1000000u-span.address))
                throw std::invalid_argument("memory span bounds");
            words+=span.count;
        }
        for(auto& r:records_) {
            r.registers24.resize(spec_.registers24.size());
            r.registers56.resize(spec_.registers56.size());
            r.context_values.resize(spec_.context_samplers.size());
            r.addresses.resize(spec_.memory.size()); r.words.resize(words);
        }
    }
    void install() {
        if(installed_) throw std::logic_error("already installed");
        if(dsp().getDebugger())throw std::logic_error("debugger already attached");
        for (auto pc : sites_)
            if(memory_.get(dsp56k::MemArea_P,pc)!=0)
                throw std::invalid_argument("capture site is not a NOP");
        saved_=dsp().getJit().getConfig();
        auto requested=saved_;
        if(spec_.request_precision) {
        // Local policies require proof that incoming blocks cannot span the site.
        auto ranges=spec_.precision_ranges;
        if(spec_.precision_begin<spec_.precision_end)
            ranges.emplace_back(spec_.precision_begin,spec_.precision_end);
        if(!ranges.empty()) {
            const auto original=saved_;
            requested.getBlockConfig=[original,ranges](dsp56k::TWord pc)->std::optional<dsp56k::JitConfig> {
                auto c=original.getBlockConfig ? original.getBlockConfig(pc) : std::nullopt;
                bool selected=false;
                for(const auto& range:ranges)
                    if(pc>=range.first && pc<range.second){selected=true;break;}
                if(!selected)return c;
                auto local=c ? *c : original;local.getBlockConfig={};
                local.maxInstructionsPerBlock=1;local.linkJitBlocks=false;
                return local;
            };
        } else {
            requested.getBlockConfig={}; requested.maxInstructionsPerBlock=1;
            requested.linkJitBlocks=false;
        }
        dsp().getJit().setConfig(requested);
        }
        // Active execution may retain generated-code return addresses. Never
        // destroyAllBlocks here, even when called through a DSP task queue.
        dsp().setDebugger(this);
        std::size_t written = 0;
        for (auto pc : sites_) {
            if(!memory_.set(dsp56k::MemArea_P,pc,0x000200)) {
                for (std::size_t i = 0; i < written; ++i) {
                    memory_.set(dsp56k::MemArea_P,sites_[i],0);
                    dsp().getJit().notifyProgramMemWrite(sites_[i]);
                }
                dsp().setDebugger(nullptr); dsp().getJit().setConfig(saved_);
                throw std::runtime_error("program write rejected");
            }
            ++written;
            dsp().getJit().notifyProgramMemWrite(pc);
        }
        installed_=true;
    }
    // Only after execution has fully stopped, not merely a queued DSP callback.
    void restoreStopped() {
        if(!installed_)return;
        if(dsp().getDebugger()!=this)
            throw std::runtime_error("capture debugger changed while installed");
        // Never overwrite a site changed by firmware after installation.
        for (auto pc : sites_)
            if(memory_.get(dsp56k::MemArea_P,pc)!=0x000200)
                throw std::runtime_error("capture site changed while installed");
        for (auto pc : sites_) {
            if(!memory_.set(dsp56k::MemArea_P,pc,0))
                throw std::runtime_error("program restore rejected");
            dsp().getJit().notifyProgramMemWrite(pc);
        }
        dsp().setDebugger(nullptr); dsp().getJit().setConfig(saved_);
        dsp().getJit().destroyAllBlocks(); installed_=false;
    }
    void onDebug() override {
        ++hits_; if(!armed_ || captured_==records_.size())return;
        auto& r=records_[captured_++]; r.observed_pc=dsp().getPC().var;
        if(spec_.capture_execution_counters) {
            r.instruction_counter=dsp().getInstructionCounter();
            r.cycles=dsp().getCycles();
        }
        // Exactly once per retained record, after observed_pc/counters and
        // before registers/memory. Sequential samples are not an atomic bundle.
        // This is callback context, not an exact source/output-frame mapping.
        for(std::size_t i=0;i<spec_.context_samplers.size();++i) {
            const auto& sampler=spec_.context_samplers[i];
            r.context_values[i]=sampler.sample(sampler.context);
        }
        for(std::size_t i=0;i<spec_.registers24.size();++i) {
            dsp56k::TReg24 v{}; dsp().readReg(spec_.registers24[i],v);r.registers24[i]=v.var;
        }
        for(std::size_t i=0;i<spec_.registers56.size();++i) {
            dsp56k::TReg56 v{}; dsp().readReg(spec_.registers56[i],v);r.registers56[i]=v.var;
        }
        std::size_t n=0;
        for(std::size_t i=0;i<spec_.memory.size();++i) {
            const auto& s=spec_.memory[i]; std::uint32_t base=s.address;
            if(s.relative) {dsp56k::TReg24 v{};dsp().readReg(s.reg,v);base=(base+v.var)&0xffffff;}
            r.addresses[i]=base;
            for(std::uint32_t j=0;j<s.count;++j)r.words[n++]=memory_.get(s.area,(base+j)&0xffffff);
        }
    }
    void arm(bool value=true){armed_=value;}
    std::size_t captured()const{return captured_;}
    std::uint64_t hits()const{return hits_;}
    const Record& record(std::size_t index)const {
        if(index>=captured_)throw std::out_of_range("capture record");
        return records_[index];
    }
    void writeJsonl(std::ostream& out)const {
        struct Flags { std::ostream& stream; std::ios_base::fmtflags old;
            ~Flags(){stream.flags(old);} } flags{out,out.flags()};
        out<<std::dec;
        for(std::size_t i=0;i<captured_;++i) {
            const auto& r=records_[i];
            out<<'{';
            if (sites_.size() == 1) out<<"\"site_pc\":"<<spec_.pc<<',';
            else {
                out<<"\"requested_sites\":[";
                for(std::size_t j=0;j<sites_.size();++j){if(j)out<<',';out<<sites_[j];}
                out<<"],";
            }
            out<<"\"observed_pc\":"<<r.observed_pc;
            if(spec_.capture_execution_counters)
                out<<",\"instruction_counter\":"<<r.instruction_counter<<",\"cycles\":"<<r.cycles;
            // Keep the legacy JSON bytes unchanged when context is not enabled.
            if(!spec_.context_samplers.empty()) {
                out<<",\"context_values\":[";
                for(std::size_t j=0;j<r.context_values.size();++j){if(j)out<<',';out<<r.context_values[j];}
                out<<']';
            }
            out<<",\"registers24\":[";
            for(std::size_t j=0;j<r.registers24.size();++j){if(j)out<<',';out<<r.registers24[j];}
            out<<"],\"registers56\":[";
            for(std::size_t j=0;j<r.registers56.size();++j){if(j)out<<',';out<<r.registers56[j];}
            out<<"],\"addresses\":[";
            for(std::size_t j=0;j<r.addresses.size();++j){if(j)out<<',';out<<r.addresses[j];}
            out<<"],\"words\":[";
            for(std::size_t j=0;j<r.words.size();++j){if(j)out<<',';out<<r.words[j];}out<<"]}\n";
        }
        if(!out)throw std::runtime_error("capture output failed");
    }
private:
    dsp56k::Memory& memory_; Dsp56300CaptureSpec spec_; dsp56k::JitConfig saved_;
    std::vector<Record> records_; std::vector<std::uint32_t> sites_;
    std::size_t captured_=0;std::uint64_t hits_=0;
    bool armed_=false,installed_=false;
};
} // namespace dsp_lab
