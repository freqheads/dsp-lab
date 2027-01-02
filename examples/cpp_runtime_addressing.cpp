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
    rt::IndexedWriteJournal<int, unsigned, 4> indexed;
    if (!indexed.stage(1, 3) || !indexed.stage(1, -27) || indexed.size() != 2 ||
        indexed.latest(1) != -27 || indexed.at(0)->value != 3) return 1;
    // Use coalescing only for plain RAM whose intermediate stores are not
    // external events. The caller canonicalizes physical alias keys first.
    rt::LatestWriteJournal<std::int32_t, std::uint32_t, 1> image;
    if (!image.stage(*address, 19) || !image.stage(*address, -27) ||
        image.size() != 1 || image.latest(*address) != -27) return 1;
    // Preserve the whole ordered history when a caller needs more capacity.
    rt::FixedWriteJournal<std::int32_t, std::uint32_t, 8> expanded;
    if (!expanded.append(pending) || !expanded.append(expanded) ||
        expanded.size() != 2 || expanded.latest(*address) != -27 ||
        pending.size() != 1) return 1;
    std::printf("address %06x staged %d\n", unsigned(*address), int(*pending.latest(*address)));
}
