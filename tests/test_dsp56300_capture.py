"""Optional capture mechanism tests with synthetic upstream doubles, no firmware."""
from pathlib import Path
import os
import shlex
import shutil
import subprocess
import tempfile
import unittest


class CaptureHeaderTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
    def test_bounded_capture_restore_and_rejections(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            headers = p / 'dsp56kEmu'
            headers.mkdir()
            (headers / 'fake.h').write_text(r'''
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <map>
namespace dsp56k {
using TWord=uint32_t;enum EReg{Reg_R0,Reg_A};enum EMemArea{MemArea_P,MemArea_X,MemArea_Y};
struct TReg24{uint32_t var=0;};struct TReg56{uint64_t var=0;};
struct JitConfig {std::function<std::optional<JitConfig>(TWord)> getBlockConfig;
uint32_t maxInstructionsPerBlock=0;bool linkJitBlocks=true,enableOptimizer=true;};
struct Jit{JitConfig cfg;int cleared=0,writes=0;const JitConfig& getConfig(){return cfg;}
void setConfig(const JitConfig& c){cfg=c;}void destroyAllBlocks(){++cleared;}
void notifyProgramMemWrite(TWord){++writes;}};
struct Memory {std::map<uint64_t,uint32_t> words;bool writable=true;TWord reject=0xffffffff;
uint32_t get(EMemArea a,TWord p){return words[(uint64_t(a)<<32)|p];}
bool set(EMemArea a,TWord p,TWord w){if(!writable||p==reject)return false;words[(uint64_t(a)<<32)|p]=w;return true;}};
class DebuggerInterface;
struct DSP {Jit jit;DebuggerInterface* debugger=nullptr;TReg24 pc{17};
Jit& getJit(){return jit;}DebuggerInterface* getDebugger(){return debugger;}
void setDebugger(DebuggerInterface* d){debugger=d;}TReg24 getPC(){return pc;}
uint64_t getInstructionCounter(){return 0x10000000000001ULL;}uint64_t getCycles(){return 0x20000000000003ULL;}
void readReg(EReg,TReg24& r){r.var=100;}void readReg(EReg,TReg56& r){r.var=0x123456789abcULL;}};
class DebuggerInterface {DSP& d;public:explicit DebuggerInterface(DSP& v):d(v){}
virtual ~DebuggerInterface()=default;DSP& dsp(){return d;}virtual void onDebug(){}};
}
''')
            for name in ['dsp.h', 'debuggerinterface.h', 'jit.h', 'jitconfig.h']:
                (headers / name).write_text('#include "fake.h"\n')
            source = p / 'test.cpp'
            source.write_text(r'''
#include <dsp_lab/dsp56300_capture.hpp>
#include <cassert>
#include <sstream>
#include <type_traits>
#include <cstdlib>
#include <new>
#include <limits>
namespace {
bool track_allocations=false;
unsigned allocations=0;
struct Context {uint64_t frame=0;mutable unsigned calls=0;};
uint64_t sample_frame(const void* opaque) noexcept {
const auto& context=*static_cast<const Context*>(opaque);++context.calls;return context.frame;
}
uint64_t sample_max(const void*) noexcept {return std::numeric_limits<uint64_t>::max();}
}
void* operator new(std::size_t size) {
if(track_allocations)++allocations;
if(auto* p=std::malloc(size))return p;throw std::bad_alloc();
}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
int main(){
using namespace dsp_lab;using namespace dsp56k;DSP d;Memory m;
static_assert(!std::is_copy_constructible<Dsp56300Capture>::value,"observer identity must be stable");
Dsp56300CaptureSpec s;s.pc=16;s.capacity=1;s.registers24={Reg_R0};s.registers56={Reg_A};
s.memory={{MemArea_Y,0xffffff,2,true,Reg_R0}};
m.set(MemArea_Y,99,0xabcdef);m.set(MemArea_Y,100,42);
Dsp56300Capture c(d,m,s);c.install();assert(m.get(MemArea_P,16)==0x200);
assert(d.jit.cfg.maxInstructionsPerBlock==0&&d.jit.cleared==0);c.onDebug();assert(c.captured()==0);
bool duplicate=false;try{c.install();}catch(const std::logic_error&){duplicate=true;}assert(duplicate);
c.arm();c.onDebug();c.onDebug();assert(c.captured()==1&&c.hits()==3);
assert(c.record(0).observed_pc==17&&c.record(0).addresses[0]==99);
assert(c.record(0).words[0]==0xabcdef&&c.record(0).words[1]==42);
assert(c.record(0).registers56[0]==0x123456789abcULL);
std::ostringstream out;out<<std::hex;c.writeJsonl(out);assert(out.str().find("11259375,42")!=std::string::npos);
assert(out.str().find("instruction_counter")==std::string::npos);
assert(out.str()=="{\"site_pc\":16,\"observed_pc\":17,\"registers24\":[100],\"registers56\":[20015998343868],\"addresses\":[99],\"words\":[11259375,42]}\n");
assert(c.record(0).context_values.empty());
bool rejected=false;try{c.record(1);}catch(const std::out_of_range&){rejected=true;}assert(rejected);
c.restoreStopped();assert(m.get(MemArea_P,16)==0&&d.getDebugger()==nullptr);
assert(d.jit.cfg.maxInstructionsPerBlock==0&&d.jit.cleared==1);
s.request_precision=true;s.precision_begin=8;s.precision_end=32;s.precision_ranges={{64,80}};Dsp56300Capture local(d,m,s);local.install();
assert(!d.jit.cfg.getBlockConfig(7));assert(d.jit.cfg.getBlockConfig(8)->maxInstructionsPerBlock==1);
assert(!d.jit.cfg.getBlockConfig(32));assert(d.jit.cfg.getBlockConfig(64)->maxInstructionsPerBlock==1);
assert(!d.jit.cfg.getBlockConfig(80));local.restoreStopped();
m.set(MemArea_P,16,7);Dsp56300Capture bad(d,m,s);rejected=false;
try{bad.install();}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
assert(m.get(MemArea_P,16)==7&&d.getDebugger()==nullptr);
m.set(MemArea_P,16,0);m.writable=false;Dsp56300Capture unwritable(d,m,s);rejected=false;
try{unwritable.install();}catch(const std::runtime_error&){rejected=true;}assert(rejected);
assert(d.getDebugger()==nullptr&&m.get(MemArea_P,16)==0);
m.writable=true;Dsp56300Capture changed(d,m,s);changed.install();m.set(MemArea_P,16,9);rejected=false;
try{changed.restoreStopped();}catch(const std::runtime_error&){rejected=true;}assert(rejected);
assert(m.get(MemArea_P,16)==9);m.set(MemArea_P,16,0x200);changed.restoreStopped();
DSP both;Memory mm;Dsp56300CaptureSpec pair;pair.pc=16;pair.additional_nop_sites={32};pair.capacity=2;pair.capture_execution_counters=true;
Dsp56300Capture two(both,mm,pair);two.install();two.arm();
assert(mm.get(MemArea_P,16)==0x200&&mm.get(MemArea_P,32)==0x200&&both.jit.cleared==0);
both.pc.var=17;two.onDebug();both.pc.var=33;two.onDebug();
assert(two.record(0).observed_pc==17&&two.record(1).observed_pc==33);
assert(two.record(0).instruction_counter==0x10000000000001ULL&&two.record(1).cycles==0x20000000000003ULL);
std::ostringstream multi;two.writeJsonl(multi);assert(multi.str().find("requested_sites")!=std::string::npos);
assert(multi.str().find("site_pc")==std::string::npos);two.restoreStopped();
assert(multi.str().find("4503599627370497")!=std::string::npos);
assert(multi.str().find("9007199254740995")!=std::string::npos);
assert(mm.get(MemArea_P,16)==0&&mm.get(MemArea_P,32)==0);
mm.reject=32;Dsp56300Capture partial(both,mm,pair);rejected=false;
try{partial.install();}catch(const std::runtime_error&){rejected=true;}assert(rejected);
assert(mm.get(MemArea_P,16)==0&&both.getDebugger()==nullptr);
mm.reject=0xffffffff;mm.set(MemArea_P,32,9);Dsp56300Capture badpair(both,mm,pair);rejected=false;
try{badpair.install();}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
assert(mm.get(MemArea_P,16)==0&&both.getDebugger()==nullptr);
pair.additional_nop_sites={16};rejected=false;
try{Dsp56300Capture duplicate(both,mm,pair);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
// Caller-owned producer context uses full uint64 values without JSON rounding.
DSP context_dsp;Memory context_memory;Context context;context.frame=0xffffffffffffffffULL;
Dsp56300CaptureSpec context_spec;context_spec.pc=64;context_spec.capacity=2;
context_spec.context_samplers={{&context,sample_frame},{nullptr,sample_max}};
Dsp56300Capture contextual(context_dsp,context_memory,context_spec);contextual.install();
contextual.onDebug();assert(context.calls==0&&contextual.captured()==0);
contextual.arm();allocations=0;track_allocations=true;contextual.onDebug();track_allocations=false;
assert(allocations==0&&context.calls==1&&contextual.captured()==1);
context.frame=0x10000000000001ULL;contextual.arm(false);contextual.onDebug();assert(context.calls==1);
contextual.arm();track_allocations=true;contextual.onDebug();contextual.onDebug();track_allocations=false;
assert(allocations==0&&context.calls==2&&contextual.captured()==2&&contextual.hits()==5);
assert(contextual.record(0).context_values[0]==0xffffffffffffffffULL);
assert(contextual.record(1).context_values[0]==0x10000000000001ULL);
assert(contextual.record(0).context_values[1]==0xffffffffffffffffULL);
std::ostringstream context_json;contextual.writeJsonl(context_json);
assert(context_json.str().find("\"context_values\":[18446744073709551615,18446744073709551615]")!=std::string::npos);
assert(context_json.str().find("\"context_values\":[4503599627370497,18446744073709551615]")!=std::string::npos);
contextual.restoreStopped();
context_spec.context_samplers={{&context,nullptr}};rejected=false;
try{Dsp56300Capture null_sampler(context_dsp,context_memory,context_spec);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
assert(context_dsp.getDebugger()==nullptr&&context_memory.get(MemArea_P,64)==0);
}
''')
            include = Path(__file__).resolve().parents[1] / 'src/dsp_lab/include'
            subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17',
                            *shlex.split(os.environ.get('CXXFLAGS', '')),
                            '-Wall', '-Wextra', '-Werror',
                            '-I' + str(p), '-I' + str(include), str(source),
                            '-o', str(p / 'test')], check=True)
            subprocess.run([str(p / 'test')], check=True)
