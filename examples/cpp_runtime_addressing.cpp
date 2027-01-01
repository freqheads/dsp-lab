// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_addressing.hpp>
#include <dsp_lab/runtime_memory.hpp>
#include <cstdint>
#include <cstdio>
int main() {
    namespace rt = dsp_lab::runtime;
    // The returned neighbor address is intentional: caller must provide its
    // real backing RAM rather than apply a second modulo or invent a value.
    const auto address = rt::advanceCircularAddress24(0x1004, 13, {6, 7}, rt::AddressDirection::add);
    if (!address) return 1;
    // Stored0x800000 is the signed minimum displacement. Reverse-carry
    // propagation produces the second element of a bit-reversed address walk.
    const auto reversed = rt::advanceBitReversedAddress24(
        0x800000, -0x800000, rt::AddressDirection::add);
    if (!reversed || *reversed != 0x400000) return 1;
    const auto registerAddress = rt::advanceDsp56300Address24(
        0x1004, 13, 0x8007, rt::AddressDirection::add);
    if (!registerAddress || *registerAddress != 0x1001) return 1;
    rt::FixedWriteJournal<std::int32_t, std::uint32_t, 4> pending;
    if (!pending.stage(*address, -27)) return 1;
    // Preserve the whole ordered history when a caller needs more capacity.
    rt::FixedWriteJournal<std::int32_t, std::uint32_t, 8> expanded;
    if (!expanded.append(pending) || !expanded.append(expanded) ||
        expanded.size() != 2 || expanded.latest(*address) != -27 ||
        pending.size() != 1) return 1;
    std::printf("address %06x staged %d\n", unsigned(*address), int(*pending.latest(*address)));
}
