// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>

namespace dsp_lab::runtime {
// Optional runtime-length radix-2 plan. Storage is owned and bounded at compile
// time; only the prepared prefix of the caller's actual Complex objects is used.
// This is a separate numerical boundary from Radix2FFT, not an exact-output
// replacement for it. No reinterpretation between std::array specializations.
template <std::size_t MaxSize, class T = float> class PreparedRadix2FFT {
    static_assert(MaxSize >= 2 && (MaxSize & (MaxSize - 1)) == 0,
                  "FFT capacity must be a power of two at least two");
    static_assert(MaxSize <= std::numeric_limits<std::size_t>::max() / 2,
                  "FFT capacity exceeds loop doubling range");
    static_assert(std::is_same<T, float>::value || std::is_same<T, double>::value,
                  "FFT sample type must be float or double");
public:
    using Complex = std::complex<T>;
    static constexpr std::size_t capacity() noexcept { return MaxSize; }

    // Setup only. Invalid lengths leave the complete previous plan intact.
    // Twiddles use T arithmetic, matching the maintained fixed plan's formula.
    bool prepare(std::size_t logicalSize) noexcept {
        if (logicalSize < 2 || logicalSize > MaxSize ||
            (logicalSize & (logicalSize - 1)) != 0) return false;
        std::size_t bits = 0;
        for (auto n = logicalSize; n > 1; n >>= 1) ++bits;
        for (std::size_t i = 0; i < logicalSize; ++i) {
            std::size_t a = i, r = 0;
            for (std::size_t b = 0; b < bits; ++b) {
                r = (r << 1) | (a & 1);
                a >>= 1;
            }
            reverse_[i] = r;
        }
        constexpr T pi = T(3.14159265358979323846);
        for (std::size_t k = 0; k < logicalSize / 2; ++k)
            roots_[k] = {std::cos(-T(2) * pi * T(k) / T(logicalSize)),
                         std::sin(-T(2) * pi * T(k) / T(logicalSize))};
        bits_ = bits;
        size_ = logicalSize;
        return true;
    }

    // There is no signal history. Reset explicitly invalidates preparation;
    // old tables need not be erased because no run can use them until prepare.
    void reset() noexcept { size_ = 0; bits_ = 0; }
    bool prepared() const noexcept { return size_ != 0; }
    std::size_t size() const noexcept { return size_; }

    // Natural-order input/output, forward unnormalized and inverse scaled 1/N.
    // available is the actual number of Complex objects accessible at values.
    // logicalSize may be any power of two in [2, size()] after one preparation;
    // prefix runs reuse the prepared tables without transcendental/setup work.
    // Invalid/unprepared calls fail before any write. Entries [N, available)
    // are untouched. No allocation, locking, I/O, input sanitation or audio delay.
    bool runPrefix(Complex* values, std::size_t available, std::size_t logicalSize,
                   bool inverse = false) const noexcept {
        const auto n = logicalSize;
        if (n < 2 || n > size_ || (n & (n - 1)) != 0 || !values || available < n)
            return false;
        std::size_t bits = 0;
        for (auto length = n; length > 1; length >>= 1) ++bits;
        const auto shift = bits_ - bits;
        // Keep permutation, butterflies and scaling together: splitting these
        // calls can change compiler complex-arithmetic lowering and contraction.
        for (std::size_t i = 0; i < n; ++i) {
            const auto reversed = reverse_[i] >> shift;
            if (i < reversed) std::swap(values[i], values[reversed]);
        }
        for (std::size_t length = 2; length <= n; length *= 2) {
            const auto half = length / 2, stride = size_ / length;
            for (std::size_t offset = 0; offset < n; offset += length)
                for (std::size_t i = 0; i < half; ++i) {
                    const auto w = inverse ? std::conj(roots_[i * stride]) : roots_[i * stride];
                    const auto a = values[offset + i];
                    const auto b = values[offset + i + half] * w;
                    values[offset + i] = a + b;
                    values[offset + i + half] = a - b;
                }
        }
        if (inverse)
            for (std::size_t i = 0; i < n; ++i) values[i] *= T(1) / T(n);
        return true;
    }
    bool run(Complex* values, std::size_t available, bool inverse = false) const noexcept {
        return runPrefix(values, available, size_, inverse);
    }
    bool runPrefix(std::array<Complex, MaxSize>& values, std::size_t logicalSize,
                   bool inverse = false) const noexcept {
        return runPrefix(values.data(), values.size(), logicalSize, inverse);
    }
    bool run(std::array<Complex, MaxSize>& values, bool inverse = false) const noexcept {
        return run(values.data(), values.size(), inverse);
    }
    bool forward(Complex* values, std::size_t available) const noexcept {
        return run(values, available);
    }
    bool inverse(Complex* values, std::size_t available) const noexcept {
        return run(values, available, true);
    }
    bool forward(Complex* values, std::size_t available, std::size_t logicalSize) const noexcept {
        return runPrefix(values, available, logicalSize);
    }
    bool inverse(Complex* values, std::size_t available, std::size_t logicalSize) const noexcept {
        return runPrefix(values, available, logicalSize, true);
    }
    bool forward(std::array<Complex, MaxSize>& values) const noexcept { return run(values); }
    bool inverse(std::array<Complex, MaxSize>& values) const noexcept { return run(values, true); }
    bool forward(std::array<Complex, MaxSize>& values, std::size_t logicalSize) const noexcept {
        return runPrefix(values, logicalSize);
    }
    bool inverse(std::array<Complex, MaxSize>& values, std::size_t logicalSize) const noexcept {
        return runPrefix(values, logicalSize, true);
    }
private:
    std::size_t size_ = 0;
    std::size_t bits_ = 0;
    std::array<std::size_t, MaxSize> reverse_{};
    std::array<Complex, MaxSize / 2> roots_{};
};
} // namespace dsp_lab::runtime
