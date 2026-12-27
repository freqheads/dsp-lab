// SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_delay.hpp>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>

namespace dsp_lab::runtime {

enum class SincPhaseInterpolation { nearest, linear };
template<class Output, std::size_t Taps, std::size_t FallbackPhases,
         std::size_t FloatPhases> class FloatStoredSincReader;

// Fixed-support, DC-normalized Lanczos interpolation. Preparation fills an
// owned bank; reads allocate nothing and acquire no state. Coordinates use
// samples, and cutoff is a fraction of Nyquist in (0,1]. No audio is queued.
template <class T = double, std::size_t Taps = 64, std::size_t Phases = 1024>
class WindowedSincReader {
    template<class, std::size_t, std::size_t, std::size_t>
    friend class FloatStoredSincReader;
    static_assert(std::is_floating_point_v<T>, "Floating-point samples required");
    static_assert(Taps >= 4 && Taps % 2 == 0, "An even tap count >=4 is required");
    static_assert(Phases > 0 && Phases < std::numeric_limits<std::size_t>::max() / Taps,
                  "Invalid phase bank size");
    static constexpr int historyDigits = std::numeric_limits<T>::digits < std::numeric_limits<double>::digits ?
        std::numeric_limits<T>::digits : std::numeric_limits<double>::digits;
  public:
    static constexpr std::size_t taps = Taps;
    static constexpr std::size_t phases = Phases;
    static constexpr std::size_t leftSupport = Taps / 2 - 1;
    static constexpr std::size_t rightSupport = Taps / 2;

    // Setup only; failure leaves the previous bank/configuration unchanged.
    bool prepare(double cutoff, SincPhaseInterpolation interpolation) noexcept {
        if (!std::isfinite(cutoff) || !(cutoff > 0. && cutoff <= 1.) ||
            (interpolation != SincPhaseInterpolation::nearest &&
             interpolation != SincPhaseInterpolation::linear)) return false;
        decltype(coefficients_) next{};
        return prepareWithBank(cutoff, interpolation, next);
    }

    // Explicit setup-only alternative. A failed nothrow scratch allocation
    // preserves the complete reader. The ordinary prepare remains allocation-free.
    bool prepareHeapStaged(double cutoff, SincPhaseInterpolation interpolation) noexcept {
        if (!std::isfinite(cutoff) || !(cutoff > 0. && cutoff <= 1.) ||
            (interpolation != SincPhaseInterpolation::nearest &&
             interpolation != SincPhaseInterpolation::linear)) return false;
        std::unique_ptr<decltype(coefficients_)> staged{
            new (std::nothrow) decltype(coefficients_){} };
        if (!staged) return false;
        return prepareWithBank(cutoff, interpolation, *staged);
    }

  private:
    bool prepareWithBank(double cutoff, SincPhaseInterpolation interpolation,
                         std::array<double, (Phases + 1) * Taps>& next) noexcept {
        for (std::size_t phase = 0; phase <= Phases; ++phase) {
            const double fraction = static_cast<double>(phase) / static_cast<double>(Phases);
            double sum = 0.;
            for (std::size_t tap = 0; tap < Taps; ++tap) {
                const double distance = fraction + static_cast<double>(leftSupport) -
                    static_cast<double>(tap);
                const double weight = std::abs(distance) >= static_cast<double>(rightSupport) ? 0. :
                    cutoff * sinc(cutoff * distance) * sinc(distance / static_cast<double>(rightSupport));
                if (!std::isfinite(weight)) return false;
                next[phase * Taps + tap] = weight;
                sum += weight;
            }
            if (!std::isfinite(sum) || !(sum > 0.)) return false;
            for (std::size_t tap = 0; tap < Taps; ++tap)
                next[phase * Taps + tap] /= sum;
        }
        coefficients_ = next;
        interpolation_ = interpolation;
        ready_ = true;
        return true;
    }

  public:
    // Setup-only exact normalized bank export; never redesigns coefficients.
    // Unprepared/nearest mode preserves output. No allocation or FP mode change.
    bool exportLinearCoefficientBank(std::array<double,(Phases+1)*Taps>& output) const noexcept {
        if(!ready_ || interpolation_!=SincPhaseInterpolation::linear)return false;
        output=coefficients_;return true;
    }

    // Caller declares the actual prepared capacity and ensures all support
    // samples have been written (or intentionally uses zero reset history).
    // Every integer age must be in [1,capacity-2]; never silently clamp.
    bool readHistory(const DelayLine<T>& history, std::size_t preparedCapacity,
                     double age, T& output) const noexcept {
        if (!ready_ || preparedCapacity < Taps + 2 || !std::isfinite(age) || age < 0. ||
            static_cast<long double>(preparedCapacity) >
                std::ldexp(1.L, historyDigits)) return false;
        const double base = std::floor(age);
        if (base < static_cast<double>(leftSupport + 1) ||
            base > static_cast<double>(preparedCapacity - 2 - rightSupport)) return false;
        std::size_t phase = 0;double mix = 0.;
        selectPhase(age - base, phase, mix);
        typename DelayLine<T>::IntegralWindow window;
        const bool useWindow = preparedCapacity == history.capacity() &&
            history.integralWindow(static_cast<std::size_t>(base) - leftSupport, Taps, window);
        double value = 0.;
        for (std::size_t tap = 0; tap < Taps; ++tap) {
            T sample;
            if (useWindow) {
                if (!window.readNext(sample)) return false;
            } else {
                sample = history.read(static_cast<T>(base - static_cast<double>(leftSupport) +
                                                     static_cast<double>(tap)));
            }
            if (!std::isfinite(sample)) return false;
            value += coefficient(phase, tap, mix) * static_cast<double>(sample);
        }
        return assign(value, output);
    }

    // Finite positions wrap cyclically in a caller-owned table. The table may
    // be shorter than the support; repeated indices are intentional.
    bool readPeriodic(const T* table, std::size_t size, double position, T& output) const noexcept {
        if (!ready_ || !table || size == 0 || !std::isfinite(position) ||
            static_cast<long double>(size) > std::ldexp(1.L, std::numeric_limits<double>::digits))
            return false;
        double wrapped = std::fmod(position, static_cast<double>(size));
        if (wrapped < 0.) wrapped += static_cast<double>(size);
        if (wrapped >= static_cast<double>(size)) wrapped = 0.;
        const double base = std::floor(wrapped);
        std::size_t phase = 0;double mix = 0.;
        selectPhase(wrapped - base, phase, mix);
        const std::size_t integer = static_cast<std::size_t>(base), left = leftSupport % size;
        std::size_t index = integer >= left ? integer - left : size - (left - integer);
        double value = 0.;
        for (std::size_t tap = 0; tap < Taps; ++tap) {
            const T sample = table[index];
            if (!std::isfinite(sample)) return false;
            value += coefficient(phase, tap, mix) * static_cast<double>(sample);
            if (++index == size) index = 0;
        }
        return assign(value, output);
    }

  private:
    static double sinc(double value) noexcept {
        constexpr double pi = 3.141592653589793238462643383279502884;
        return value == 0. ? 1. : std::sin(pi * value) / (pi * value);
    }
    void selectPhase(double fraction, std::size_t& phase, double& mix) const noexcept {
        const double scaled = fraction * static_cast<double>(Phases);
        if (interpolation_ == SincPhaseInterpolation::nearest) {
            phase = static_cast<std::size_t>(std::floor(scaled + .5));
            mix = 0.;
        } else {
            phase = static_cast<std::size_t>(std::floor(scaled));
            mix = scaled - static_cast<double>(phase);
        }
    }
    double coefficient(std::size_t phase, std::size_t tap, double mix) const noexcept {
        const double first = coefficients_[phase * Taps + tap];
        return mix == 0. ? first : first + mix * (coefficients_[(phase + 1) * Taps + tap] - first);
    }
    static bool assign(double value, T& output) noexcept {
        if (!std::isfinite(value) || std::abs(value) > static_cast<double>(std::numeric_limits<T>::max()))
            return false;
        output = static_cast<T>(value);
        return true;
    }
    std::array<double, (Phases + 1) * Taps> coefficients_{};
    SincPhaseInterpolation interpolation_ = SincPhaseInterpolation::linear;
    bool ready_ = false;
};

} // namespace dsp_lab::runtime
