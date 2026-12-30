// SPDX-License-Identifier: MIT
// Optional external-emulator differential check; no firmware or captured words.
#include <dsp_lab/runtime_addressing.hpp>
#include "dsp56kEmu/dsp.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
extern "C" std::uint32_t dspLabExternalAddressOracle(
    std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t, std::int32_t, bool);
int main() {
    namespace rt = dsp_lab::runtime;
    using namespace dsp56k;
    DefaultMemoryValidator validator; Peripherals56367 py; Peripherals56362 px(&py);
    Memory memory(validator, 0x100000, 0x100000, 0x20000); DSP dsp(memory, &px, &py);
    std::uint64_t checks = 0, modifiers = 0; std::uint32_t random = 0x980099;
    const auto verify = [&](std::uint32_t modifier) {
        dsp.writeReg(Reg_M5, TReg24(modifier));
        const auto& regs = dsp.readRegs(); ++modifiers;
        for (unsigned trial = 0; trial < 24; ++trial) {
            random = random * 1664525u + 1013904223u;
            const auto address = trial < 8 ? std::array<std::uint32_t,8>{{0,1,0x49951,0x499c0,0x7fffff,0x800000,0xfffffe,0xffffff}}[trial] : random & 0xffffffu;
            random = random * 1664525u + 1013904223u;
            const auto displacement = trial < 12 ? std::array<std::int32_t,12>{{0,1,2,-1,-2,7,13,-13,0x7fffff,-0x800000,65536,-65536}}[trial] : (std::int32_t(random & 0xffffffu) - 0x800000);
            for (bool add : {false, true}) {
                const auto expected = dspLabExternalAddressOracle(address,
                    std::uint32_t(displacement), modifier, regs.mMask[5],
                    std::int32_t(regs.mModulo[5]), add);
                const auto actual = rt::advanceDsp56300Address24(address, displacement, modifier,
                    add ? rt::AddressDirection::add : rt::AddressDirection::subtract);
                ++checks;
                if (!actual || *actual != expected) {
                    std::fprintf(stderr, "m=%06x r=%06x n=%d add=%d expected=%06x actual=%06x\n", modifier,address,displacement,int(add),expected,actual.value_or(0xffffffff));
                    std::exit(1);
                }
            }
        }
    };
    for (unsigned upper : {0u,1u,0x7fu,0x80u,0xffu}) {
        for (unsigned low = 0; low <= 0x7fff; ++low) verify((upper << 16) | low);
        verify((upper << 16) | 0xffff);
        for (unsigned base : {0x8000u,0xc000u}) for (unsigned bits = 0; bits < 15; ++bits)
            verify((upper << 16) | base | ((1u << bits) - 1));
    }
    // Diagnostic non-power-of-two masks are deliberately isolated. The
    // emulator reports these configurations; arithmetic still has a defined
    // masked-field result and is not a physical-hardware validity claim.
    for (unsigned modifier : {0x8002u,0x8015u,0xfffeu,0x018155u,0xff8123u}) verify(modifier);
    std::printf("PASS DSP56300 full modifier addressing modifiers=%llu exact_checks=%llu\n",
        static_cast<unsigned long long>(modifiers), static_cast<unsigned long long>(checks));
}
