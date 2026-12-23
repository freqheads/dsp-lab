#pragma once
// Portable C++17 binary-word primitives. No chip, device, or firmware layout.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace dsp_lab {

enum class ByteOrder { little, big };

struct WordFormat {
    unsigned storage_bytes;
    unsigned payload_bits;
    ByteOrder byteorder;
    unsigned bit_offset = 0; // Low padding bits before the meaningful payload.
};

inline void validate(WordFormat format) {
    if (format.storage_bytes < 1 || format.storage_bytes > 8 ||
        format.payload_bits < 1 || format.payload_bits > 64 ||
        format.bit_offset > 64 - format.payload_bits ||
        format.payload_bits + format.bit_offset > 8 * format.storage_bytes)
        throw std::invalid_argument("Payload does not fit its storage slot");
}

inline std::uint64_t payload_mask(unsigned bits) {
    if (bits < 1 || bits > 64) throw std::invalid_argument("Word width must be 1..64");
    // Avoid shifting by the full type width, which is undefined in C++.
    return bits == 64 ? std::numeric_limits<std::uint64_t>::max() : (std::uint64_t{1} << bits) - 1;
}

inline std::int64_t sign_extend(std::uint64_t value, unsigned bits) {
    const auto mask = payload_mask(bits);
    if (value & ~mask) throw std::invalid_argument("Word contains non-payload bits");
    if (!(value & (std::uint64_t{1} << (bits - 1)))) return static_cast<std::int64_t>(value);
    // The complement fits int64_t, even for a 64-bit negative payload. This
    // avoids implementation-defined unsigned-to-signed overflow conversions.
    return -1 - static_cast<std::int64_t>((~value) & mask);
}

// Mathematical floor(value / 2^shift), for every int64_t and unsigned shift.
// A shift of zero is identity; shifts >= 63 return -1 for negatives, else zero.
// Unlike a negative signed right shift in C++17, this is fully specified.
constexpr std::int64_t floor_shift_right(std::int64_t value, unsigned shift) noexcept {
    if (shift >= 63) return value < 0 ? -1 : 0;
    if (value >= 0)
        return static_cast<std::int64_t>(static_cast<std::uint64_t>(value) >> shift);
    // -(value + 1) is in [0, INT64_MAX], including when value is INT64_MIN.
    // Its shifted value fits int64_t; the final -1 subtraction cannot overflow.
    return -1 - static_cast<std::int64_t>(static_cast<std::uint64_t>(-(value + 1)) >> shift);
}

template<unsigned Shift>
constexpr std::int64_t floor_shift_right(std::int64_t value) noexcept {
    return floor_shift_right(value, Shift);
}

inline std::uint64_t read_unsigned_word(const std::uint8_t* data, std::size_t size,
                                        std::size_t index, WordFormat format) {
    validate(format);
    if ((!data && size) || size % format.storage_bytes || index >= size / format.storage_bytes)
        throw std::out_of_range("Word index or byte count outside the image");
    const auto offset = index * format.storage_bytes;
    std::uint64_t stored = 0;
    for (unsigned i = 0; i < format.storage_bytes; ++i) {
        if (format.byteorder == ByteOrder::little)
            stored |= std::uint64_t{data[offset + i]} << (8 * i);
        else
            stored = (stored << 8) | data[offset + i];
    }
    const auto mask = payload_mask(format.payload_bits) << format.bit_offset;
    if (stored & ~mask) throw std::invalid_argument("Nonzero storage padding bits");
    return stored >> format.bit_offset;
}

inline std::int64_t read_signed_word(const std::uint8_t* data, std::size_t size,
                                     std::size_t index, WordFormat format) {
    return sign_extend(read_unsigned_word(data, size, index, format), format.payload_bits);
}

} // namespace dsp_lab
