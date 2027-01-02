// SPDX-License-Identifier: MIT
// Optional externally supplied DSP56300 interpreter witness. Synthetic BSET
// data-register programs only: no device firmware, tables, audio or callbacks.
#include <dsp_lab/runtime_word_bits.hpp>
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/debuggerinterface.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <random>
#include <stdexcept>
using namespace dsp56k;
namespace r = dsp_lab::runtime;
struct Observer final : DebuggerInterface {
    bool armed = false;
    unsigned operations = 0, dataReads = 0, writes = 0;
    explicit Observer(DSP& d) : DebuggerInterface(d) { d.setDebugger(this); }
    ~Observer() override { dsp().setDebugger(nullptr); }
    void onExec(unsigned) override { if (armed) ++operations; }
    void onMemoryRead(EMemArea area, TWord) override {
        if (armed && area != MemArea_P) ++dataReads;
    }
    void onMemoryWrite(EMemArea, TWord, TWord) override { if (armed) ++writes; }
};
static bool same(const DspRegs& a, const DspRegs& b) {
    if (a.x.var != b.x.var || a.y.var != b.y.var || a.a.var != b.a.var || a.b.var != b.b.var ||
        a.sr.var != b.sr.var || a.omr.var != b.omr.var || a.pc.var != b.pc.var ||
        a.la.var != b.la.var || a.lc.var != b.lc.var || a.sp.var != b.sp.var ||
        a.sc.var != b.sc.var || a.sz.var != b.sz.var || a.vba.var != b.vba.var ||
        a.ep.var != b.ep.var) return false;
    for (unsigned i = 0; i < 8; ++i)
        if (a.r[i].var != b.r[i].var || a.n[i].var != b.n[i].var ||
            a.m[i].var != b.m[i].var || a.mMask[i] != b.mMask[i] ||
            a.mModulo[i] != b.mModulo[i]) return false;
    for (unsigned i = 0; i < 16; ++i) if (a.ss[i].var != b.ss[i].var) return false;
    return true;
}
int main() { try {
    static_assert(!g_useJIT && DSP56300_DEBUGGER == 1, "observed interpreter required");
    DefaultMemoryValidator validator;
    PeripheralsNop x, y;
    Memory memory(validator, 0x100000, 0x100000, 0x20000);
    DSP dsp(memory, &x, &y);
    Observer observer(dsp);
    constexpr unsigned opcode = 0x0ac460; // BSET #bit,X0: bit selector in bits4..0.
    for (unsigned bit = 0; bit < 24; ++bit) {
        const unsigned pc = 0x100 + bit * 2;
        memory.set(MemArea_P, pc, opcode | bit);
        memory.set(MemArea_P, pc + 1, 0);
        std::string text;
        if (dsp.disassembler().disassemble(text, opcode | bit, 0, 0, 0, pc) != 1 ||
            dsp.getOpcodeCycles(pc) != 2 || text.find("bset") == std::string::npos ||
            text.find("x0") == std::string::npos) return 2;
        std::cout << "OPCODE BSET_X0 bit=" << bit << " opcode=" << std::hex
                  << std::setw(6) << std::setfill('0') << memory.get(MemArea_P, pc)
                  << std::dec << " words=1 cycles=2 text=" << text << '\n';
    }
    const auto put = [&](EReg reg, unsigned value) {
        if (!dsp.writeReg(reg, TReg24(value))) throw std::runtime_error("register write");
    };
    const std::array<unsigned, 16> values{{0, 1, 2, 3, 0x7f, 0x80, 0xffff, 0x10000,
        0x1fffff, 0x200000, 0x400000, 0x7fffff, 0x800000, 0xaaaaaa, 0xfffffe, 0xffffff}};
    constexpr unsigned boundaryCases = 24 * 16 * 256 * 3;
    constexpr unsigned randomCases = 65536;
    std::mt19937_64 rng(0x563b5e7ULL);
    std::uint64_t cases = 0, carry0 = 0, carry1 = 0;
    for (unsigned test = 0; test < boundaryCases + randomCases; ++test) {
        const unsigned scaleIndex = test % 3;
        const unsigned bit = test < boundaryCases ? test / (16 * 256 * 3) : unsigned(rng()) % 24;
        const unsigned valueIndex = (test / (256 * 3)) % 16;
        const unsigned word = test < boundaryCases ? values[valueIndex] : unsigned(rng()) & 0xffffffu;
        for (unsigned i = 0; i < 16; ++i) {
            put(Reg_SP, i);
            put(Reg_SSH, unsigned(rng()) & 0xffffffu);
            put(Reg_SSL, unsigned(rng()) & 0xffffffu);
        }
        put(Reg_SP, unsigned(rng()) & 31);
        if (!dsp.writeReg(Reg_SC, TReg5(unsigned(rng()) & 31))) return 2;
        for (unsigned i = 0; i < 8; ++i) {
            put(EReg(Reg_R0 + i), unsigned(rng()) & 0xffffffu);
            put(EReg(Reg_N0 + i), unsigned(rng()) & 0xffffffu);
            put(EReg(Reg_M0 + i), 0xffffff);
        }
        for (EReg reg : {Reg_X1, Reg_Y0, Reg_Y1}) put(reg, unsigned(rng()) & 0xffffffu);
        if (!dsp.writeReg(Reg_A, TReg56(rng() & 0xffffffffffffffULL)) ||
            !dsp.writeReg(Reg_B, TReg56(rng() & 0xffffffffffffffULL))) return 2;
        put(Reg_X0, word);
        const auto ccr = test < boundaryCases ? (test / 3) & 255 : unsigned(rng()) & 255;
        put(Reg_SR, (unsigned(rng()) & 0xe80300u) | ccr |
            std::array<unsigned, 3>{{0, 0x400, 0x800}}[scaleIndex]);
        put(Reg_LA, 0x13000 + (unsigned(rng()) & 0xfff));
        put(Reg_LC, unsigned(rng()) & 0xffffffu);
        const unsigned pc = 0x100 + bit * 2;
        dsp.setPC(pc);
        const auto before = dsp.readRegs();
        const auto actualWord = std::uint32_t(before.x.var & 0xffffffu);
        if (actualWord != word) return 3;
        const auto result = r::setDsp56300Word24Bit({actualWord, unsigned(before.sr.var)}, bit);
        if (!result) return 3;
        auto expected = before;
        expected.x.var = (expected.x.var & ~std::uint64_t{0xffffff}) | result->word;
        expected.sr.var = result->status;
        expected.pc.var = pc + 1;
        const auto instructions = dsp.getInstructionCounter(), cycles = dsp.getCycles();
        observer.operations = observer.dataReads = observer.writes = 0;
        observer.armed = true;
        dsp.execInterpreter();
        observer.armed = false;
        if (!same(expected, dsp.readRegs()) || observer.operations != 1 ||
            observer.dataReads || observer.writes || dsp.getInstructionCounter() != instructions + 1 ||
            dsp.getCycles() != cycles + 2 || memory.get(MemArea_P, pc) != (opcode | bit) ||
            memory.get(MemArea_P, pc + 1) != 0) {
            std::cerr << "bit-set witness case=" << test << " bit=" << bit
                      << " word=" << std::hex << word << " SR=" << unsigned(before.sr.var)
                      << " expected=" << result->status << " actual=" << unsigned(dsp.readRegs().sr.var)
                      << std::dec << '\n';
            return 4;
        }
        if (result->status & 1u) ++carry1; else ++carry0;
        ++cases;
    }
    std::cout << "PASS synthetic_word_bit_set cases=" << cases
              << " positions=24 boundaryCases=" << boundaryCases << " randomCases=" << randomCases
              << " carry0=" << carry0 << " carry1=" << carry1
              << " literalFacts=24 fullCoreAndRaw16=1 dataReads=0 writes=0"
                 " actualInstructions=" << cases << " actualModelCycles=" << cases * 2
              << " firmwareUsed=0 hardwareClaim=0\n";
    return 0;
} catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; } }
