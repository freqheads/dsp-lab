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
    // Floor division is explicit for negative inputs, including INT64_MIN.
    constexpr auto floored = dsp_lab::floor_shift_right<1>(-3); // -2, not -1.
    static_assert(floored == -2, "The primitive is usable at compile time");
    return value == -524288 && dsp_lab::floor_shift_right(-1, 64) == -1 ? 0 : 1;
}
