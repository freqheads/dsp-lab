// SPDX-License-Identifier: MIT
// External oracle only. Compile this translation unit without sanitizing the
// third-party inline AGU's existing signed-shift implementation. The candidate
// helper and comparison driver remain instrumented independently.
#include "dsp56kEmu/agu.h"
#include <cstdint>
extern "C" std::uint32_t dspLabExternalAddressOracle(
    std::uint32_t address, std::uint32_t displacement, std::uint32_t modifier,
    std::uint32_t mask, std::int32_t correction, bool add) {
    if (add) dsp56k::AGU::updateAddressRegister<true>(address, displacement, modifier, mask, correction);
    else dsp56k::AGU::updateAddressRegister<false>(address, displacement, modifier, mask, correction);
    return address;
}
