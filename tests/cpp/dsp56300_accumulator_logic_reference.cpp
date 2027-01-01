// SPDX-License-Identifier: MIT
// Synthetic, pure-ALU original-interpreter differential; no device firmware.
// Literal/manual word expectations are independent of the reusable kernels.
#include "dsp56kEmu/dsp.h"
#include <dsp_lab/runtime_accumulator_logic.hpp>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <utility>
using namespace dsp56k;
namespace rt = dsp_lab::runtime;
using Value = rt::Dsp56300Accumulator56;
static_assert(!g_useJIT, "Matching interpreter-only reference required");
static_assert(DSP56300_DEBUGGER == 0, "Matching DEBUGGER0 reference required");

namespace {
constexpr std::uint64_t wordBase = 0x1000000ULL;
constexpr std::uint64_t extensionBase = 0x1000000000000ULL;
constexpr std::uint64_t mask56 = 0xffffffffffffffULL;
enum Operation : unsigned { bitAnd, leftOne, rightOne };
constexpr std::array<const char*, 3> names{{"AND", "LSL1", "LSR1"}};
constexpr std::array<std::array<unsigned, 2>, 3> opcodes{{
    {{0x0140c6, 0x0140ce}}, {{0x200033, 0x20003b}}, {{0x200023, 0x20002b}}
}};
struct Literal { Operation operation; Value input; unsigned operand; Value expected; };
constexpr std::array<Literal, 20> literals{{
    {bitAnd, {0xababcdef012345ULL, 0x8880ff}, 0x0f0000, {0xab0b0000012345ULL, 0x8880f1}},
    {bitAnd, {0x80000000000001ULL, 0x31}, 0xffffff, {0x80000000000001ULL, 0x35}},
    {bitAnd, {0x00800000000000ULL, 0x75}, 0xffffff, {0x00800000000000ULL, 0x79}},
    {bitAnd, {0xff800000ffffffULL, 0x8f}, 0, {0xff000000ffffffULL, 0x85}},
    {bitAnd, {0x007fffff123456ULL, 0x83}, 0x800000, {0x00000000123456ULL, 0x85}},
    {bitAnd, {0x80000000000000ULL, 0x0f}, 0xffffff, {0x80000000000000ULL, 0x05}},
    {bitAnd, {0x00000000000001ULL, 0}, 0xffffff, {0x00000000000001ULL, 0x04}},
    {bitAnd, {0x0187ffff654321ULL, 0x8880ff}, 0x078000, {0x01078000654321ULL, 0x8880f1}},
    {leftOne, {0x80000000000001ULL, 0x31}, 0, {0x80000000000001ULL, 0x34}},
    {leftOne, {0x00800000000000ULL, 0x75}, 0, {0x00000000000000ULL, 0x75}},
    {leftOne, {0x00400000000001ULL, 0x83}, 0, {0x00800000000001ULL, 0x88}},
    {leftOne, {0xff000001ffffffULL, 0xff}, 0, {0xff000002ffffffULL, 0xf0}},
    {leftOne, {0xffffffffffffffULL, 0}, 0, {0xfffffffeffffffULL, 0x09}},
    {leftOne, {0x01ffffff000001ULL, 0x8880ff}, 0, {0x01fffffe000001ULL, 0x8880f9}},
    {rightOne, {0x80000000000001ULL, 0x31}, 0, {0x80000000000001ULL, 0x34}},
    {rightOne, {0x00800000000000ULL, 0x75}, 0, {0x00400000000000ULL, 0x70}},
    {rightOne, {0x00400000000001ULL, 0x83}, 0, {0x00200000000001ULL, 0x80}},
    {rightOne, {0xff000001ffffffULL, 0xff}, 0, {0xff000000ffffffULL, 0xf5}},
    {rightOne, {0xffffffffffffffULL, 0}, 0, {0xff7fffffffffffULL, 0x01}},
    {rightOne, {0x01ffffff000001ULL, 0x8880ff}, 0, {0x017fffff000001ULL, 0x8880f1}}
}};

Value manualResult(Operation operation, Value input, unsigned operand) {
    const auto oldWord = unsigned((input.accumulator / wordBase) % wordBase);
    unsigned word = oldWord, carry = input.status % 2;
    if (operation == bitAnd) word &= operand;
    else if (operation == leftOne) {
        carry = oldWord >= 0x800000u;
        word = unsigned((std::uint64_t(oldWord) * 2) % wordBase);
    } else {
        carry = oldWord % 2;
        word = oldWord / 2;
    }
    const auto raw = (input.accumulator / extensionBase) * extensionBase +
        std::uint64_t(word) * wordBase + input.accumulator % wordBase;
    const auto status = (input.status / 16) * 16 + carry +
        (word >= 0x800000u ? 8u : 0u) + (word == 0 ? 4u : 0u);
    return {raw, status};
}
}

int main() {
    DefaultMemoryValidator validator;
    PeripheralsNop px, py;
    Memory memory(validator, 0x100000, 0x100000, 0x20000);
    DSP dsp(memory, &px, &py);
    const auto write = [&](EReg id, unsigned value) {
        if (!dsp.writeReg(id, TReg24(value))) std::abort();
    };
    const auto read = [&](EReg id) {
        TReg24 value;
        if (!dsp.readReg(id, value)) std::abort();
        return unsigned(value.var);
    };
    std::mt19937_64 random(0x56300a1d34ULL);
    std::array<std::pair<EReg, unsigned>, 30> context{};
    unsigned index = 0;
    for (unsigned i = 0; i < 8; ++i) {
        context[index++] = {EReg(Reg_R0+i), unsigned(random()) & 0xffffffu};
        context[index++] = {EReg(Reg_N0+i), unsigned(random()) & 0xffffffu};
        context[index++] = {EReg(Reg_M0+i), i % 2 ? 0xffffffu : 0x1fu};
    }
    for (EReg id : {Reg_X0, Reg_X1, Reg_Y0, Reg_Y1, Reg_LA, Reg_LC})
        context[index++] = {id, unsigned(random()) & 0xffffffu};
    // Keep the synthetic PC outside a possible caller-owned loop end.
    context[28].second = 0x4567;
    for (const auto& item : context) write(item.first, item.second);
    std::array<std::uint64_t, 16> slots{};
    for (unsigned i = 0; i < slots.size(); ++i) {
        const auto high = unsigned(random()) & 0xffffffu;
        const auto low = unsigned(random()) & 0xffffffu;
        write(Reg_SP, i); write(Reg_SSH, high); write(Reg_SSL, low);
        slots[i] = std::uint64_t(high) * wordBase + low;
        if (std::uint64_t(dsp.readRegs().ss[i].var) != slots[i]) return 2;
    }
    for (unsigned operation = 0; operation < 3; ++operation)
    for (unsigned target = 0; target < 2; ++target) {
        std::string text;
        const auto words = dsp.disassembler().disassemble(text, opcodes[operation][target], 0x0f0000, 0, 0, 0x1800);
        const auto mnemonic = operation == bitAnd ? "and" : operation == leftOne ? "lsl" : "lsr";
        if (unsigned(words) != (operation == bitAnd ? 2u : 1u) ||
            text.find(mnemonic) == std::string::npos || text.empty() ||
            text.back() != (target ? 'b' : 'a')) return 2;
        std::printf("OPCODE %s target=%c opcode=%06x words=%u text=%s\n",
            names[operation], target ? 'B' : 'A', opcodes[operation][target], unsigned(words), text.c_str());
    }
    std::array<std::uint64_t, 3> cases{};
    std::uint64_t checks = 0, apiChecks = 0, literalCases = 0;
    std::uint64_t middleZeroWithOtherBits = 0, middleSignDiffersRawSign = 0;
    std::array<std::array<std::array<std::array<std::array<bool, 256>, 2>, 2>, 3>, 3> ccrSeen{};
    std::array<std::array<std::array<std::array<std::array<std::array<bool, 32>, 16>, 2>, 2>, 3>, 3> stackSeen{};
    const auto check = [&](Operation operation, unsigned mode, unsigned rm,
                           unsigned target, unsigned test, Value input,
                           unsigned operand, Value expected, bool literal) {
        const auto before = input;
        const auto wanted = operation == bitAnd ? rt::andDsp56300Accumulator56(input, operand) :
            operation == leftOne ? rt::logicalShiftLeftOneDsp56300Accumulator24(input) :
                rt::logicalShiftRightOneDsp56300Accumulator24(input);
        apiChecks += 4;
        if (!wanted || wanted->accumulator != expected.accumulator || wanted->status != expected.status ||
            input.accumulator != before.accumulator || input.status != before.status) {
            std::fprintf(stderr, "native manual/literal mismatch operation=%s mode=%u rm=%u target=%u test=%u raw=%llx mask=%x SR=%x\n",
                names[operation], mode, rm, target, test, (unsigned long long)input.accumulator, operand, input.status);
            return false;
        }
        const auto peer = random() & mask56;
        const auto ordinal = cases[0] + cases[1] + cases[2];
        const unsigned pointer = unsigned((ordinal / 2) % 16);
        const unsigned count = unsigned((ordinal / 32) % 32);
        write(Reg_SP, pointer);
        if (!dsp.writeReg(Reg_SC, TReg5(count)) ||
            !dsp.writeReg(Reg_A, TReg56(target ? peer : input.accumulator)) ||
            !dsp.writeReg(Reg_B, TReg56(target ? input.accumulator : peer))) return false;
        write(Reg_SR, input.status);
        TReg5 actualCount;
        if (read(Reg_SR) != input.status || !dsp.readReg(Reg_SC, actualCount) ||
            unsigned(actualCount.var) != count || read(Reg_SP) != pointer) return false;
        dsp.memWriteP(0x1800, opcodes[operation][target]);
        dsp.memWriteP(0x1801, operand);
        dsp.setPC(0x1800);
        const auto epoch = dsp.getInstructionCounter();
        dsp.execInterpreter();
        TReg56 actual, untouched;
        if (!dsp.readReg(target ? Reg_B : Reg_A, actual) ||
            !dsp.readReg(target ? Reg_A : Reg_B, untouched) ||
            !dsp.readReg(Reg_SC, actualCount)) return false;
        checks += 8;
        if (std::uint64_t(actual.var) != expected.accumulator || read(Reg_SR) != expected.status ||
            std::uint64_t(untouched.var) != peer || unsigned(actualCount.var) != count ||
            read(Reg_SP) != pointer || unsigned(dsp.getPC().var) != (operation == bitAnd ? 0x1802u : 0x1801u) ||
            dsp.getCurrentInstructionPC() != 0x1800 || dsp.getInstructionCounter() != epoch+1) {
            std::fprintf(stderr, "original mismatch operation=%s mode=%u rm=%u target=%u test=%u literal=%u raw=%llx mask=%x SR=%x wanted=%llx/%x actual=%llx/%x peer=%llx/%llx SP=%u/%u SC=%u/%u PC=%x\n",
                names[operation], mode, rm, target, test, unsigned(literal),
                (unsigned long long)input.accumulator, operand, input.status,
                (unsigned long long)expected.accumulator, expected.status,
                (unsigned long long)actual.var, read(Reg_SR), (unsigned long long)peer,
                (unsigned long long)untouched.var, pointer, read(Reg_SP), count,
                unsigned(actualCount.var), unsigned(dsp.getPC().var));
            return false;
        }
        const std::array<std::uint64_t, 2> full{{target ? peer : expected.accumulator, target ? expected.accumulator : peer}};
        for (unsigned accumulator = 0; accumulator < 2; ++accumulator) {
            TReg8 extension;
            if (!dsp.readReg(accumulator ? Reg_B2 : Reg_A2, extension)) return false;
            checks += 3;
            if (read(accumulator ? Reg_B0 : Reg_A0) != full[accumulator] % wordBase ||
                read(accumulator ? Reg_B1 : Reg_A1) != (full[accumulator] / wordBase) % wordBase ||
                unsigned(extension.var) != full[accumulator] / extensionBase) return false;
        }
        for (const auto& item : context) { ++checks; if (read(item.first) != item.second) return false; }
        for (unsigned i = 0; i < slots.size(); ++i) {
            ++checks;
            if (std::uint64_t(dsp.readRegs().ss[i].var) != slots[i]) return false;
        }
        const auto middle = (expected.accumulator / wordBase) % wordBase;
        middleZeroWithOtherBits += middle == 0 && expected.accumulator != 0;
        middleSignDiffersRawSign += (middle >= 0x800000u) != (expected.accumulator >= 0x80000000000000ULL);
        ccrSeen[operation][mode][rm][target][input.status % 256] = true;
        stackSeen[operation][mode][rm][target][pointer][count] = true;
        ++cases[operation]; literalCases += literal;
        return true;
    };
    for (unsigned mode = 0; mode < 3; ++mode) for (unsigned rm = 0; rm < 2; ++rm)
    for (const auto& row : literals) for (unsigned target = 0; target < 2; ++target) {
        const unsigned flags = (mode == 1 ? 0x400u : mode == 2 ? 0x800u : 0u) | (rm ? 0x200000u : 0u);
        Value input{row.input.accumulator, (row.input.status & ~0x200c00u) | flags};
        Value expected{row.expected.accumulator, (row.expected.status & ~0x200c00u) | flags};
        const auto formula = manualResult(row.operation, input, row.operand);
        if (formula.accumulator != expected.accumulator || formula.status != expected.status) return 3;
        if (!check(row.operation, mode, rm, target, 0, input, row.operand, expected, true)) return 1;
    }
    constexpr std::array<unsigned, 16> words{{0,1,2,3,0x3fffff,0x400000,0x7fffff,0x800000,
        0x800001,0xffffff,0x0f0000,0x078000,0xaaaaaa,0x555555,0xff00ff,0x00ff00}};
    for (unsigned operation = 0; operation < 3; ++operation)
    for (unsigned mode = 0; mode < 3; ++mode) for (unsigned rm = 0; rm < 2; ++rm)
    for (unsigned test = 0; test < 65536; ++test) {
        auto raw = random() & mask56;
        if (test % 4 == 1) raw = (raw / extensionBase) * extensionBase +
            std::uint64_t(words[(test/4) % words.size()]) * wordBase + raw % wordBase;
        if (test % 4 == 3) raw = (raw / extensionBase) * extensionBase + raw % wordBase;
        const unsigned operand = test % 3 ? words[(test/3) % words.size()] : unsigned(random()) & 0xffffffu;
        const unsigned status = (unsigned(random()) & 0xffffffu & ~0x324c00u) |
            (mode == 1 ? 0x400u : mode == 2 ? 0x800u : 0u) | (rm ? 0x200000u : 0u);
        const Value input{raw, status};
        const auto expected = manualResult(Operation(operation), input, operand);
        for (unsigned target = 0; target < 2; ++target)
            if (!check(Operation(operation), mode, rm, target, test, input, operand, expected, false)) return 1;
    }
    for (const auto& operation : ccrSeen) for (const auto& mode : operation)
    for (const auto& rm : mode) for (const auto& target : rm)
    for (bool seen : target) if (!seen) return 4;
    for (const auto& operation : stackSeen) for (const auto& mode : operation)
    for (const auto& rm : mode) for (const auto& target : rm)
    for (const auto& pointer : target) for (bool seen : pointer) if (!seen) return 4;
    if (!middleZeroWithOtherBits || !middleSignDiffersRawSign || literalCases != 240 ||
        cases != std::array<std::uint64_t,3>{{786528,786504,786504}}) return 4;
    std::printf("PASS synthetic_accumulator_logic AND_cases=%llu LSL1_cases=%llu LSR1_cases=%llu total_cases=%llu literal_controls=%llu exact_checks=%llu native_api_checks=%llu zero_middle_nonzero_raw=%llu middle_sign_differs_raw=%llu all_CCR_cells=1 all_SP_SC_cells=1 raw56/fullSR/scaling012/RM01/bothAccumulators/unchangedPeerAndAliases/unchanged_context30/packedSlots16/actualSP_SC5/PC_retirement=1 pure_ALU_no_parallel_transfer=1 variable_count_unqualified=1 original_model_only=1 hardware_unexecuted=1\n",
        (unsigned long long)cases[0], (unsigned long long)cases[1], (unsigned long long)cases[2],
        (unsigned long long)(cases[0]+cases[1]+cases[2]), (unsigned long long)literalCases,
        (unsigned long long)checks, (unsigned long long)apiChecks,
        (unsigned long long)middleZeroWithOtherBits, (unsigned long long)middleSignDiffersRawSign);
}
