// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_word_bits.hpp>
#include <iostream>
int main() {
    const auto first = dsp_lab::runtime::setDsp56300Word24Bit({0, 0xff}, 0);
    const auto second = dsp_lab::runtime::setDsp56300Word24Bit({1, 0}, 0);
    if (!first || !second) return 1;
    for (const auto value : {*first, *second})
        std::cout << std::hex << value.word << ' ' << value.status << '\n';
}
