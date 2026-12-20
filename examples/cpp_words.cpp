// Build: c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_words.cpp -o words
#include <dsp_lab/words.hpp>
#include <cstdint>
#include <iostream>

int main() {
    // A synthetic 20-bit payload in a four-byte, big-endian storage slot.
    // No device format or firmware file is needed to run this example.
    const std::uint8_t data[]{0x00, 0x08, 0x00, 0x00};
    const dsp_lab::WordFormat format{4, 20, dsp_lab::ByteOrder::big};
    const auto value = dsp_lab::read_signed_word(data, sizeof(data), 0, format);
    std::cout << value << '\n'; // -524288: the negative full-scale 20-bit value.
    return value == -524288 ? 0 : 1;
}
