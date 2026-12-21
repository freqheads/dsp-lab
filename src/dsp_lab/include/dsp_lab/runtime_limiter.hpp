// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace dsp_lab::runtime {
// Stereo-linked peak guard followed by two convex gain-smoothing windows.
// The delay provides the required future context without allocating in process.
template <std::size_t PeakCapacity = 1024, std::size_t AudioCapacity = 512,
          std::size_t WindowCapacity = 129>
class PeakLimiter {
    static_assert((PeakCapacity & (PeakCapacity - 1)) == 0 && PeakCapacity >= 4);
    static_assert(WindowCapacity >= 2, "limiter requires gain window storage");
    static_assert((AudioCapacity & (AudioCapacity - 1)) == 0 && AudioCapacity >= 4);

  public:
    static constexpr float ceiling = .98855555f;
    // prepare is not an audio callback. Throws before changing state if the
    // requested future-context window exceeds the compile-time storage.
    void prepare(int scale, float requestedCeiling = ceiling, int halfWindow = 32) {
        if (scale < 1 || halfWindow < 1 || !(requestedCeiling > 0.f) ||
            !std::isfinite(requestedCeiling) ||
            std::uint64_t(scale) * std::uint64_t(halfWindow) >
                (std::min({(PeakCapacity - 2) / 2, (AudioCapacity - 1) / 2, WindowCapacity - 1})))
            throw std::invalid_argument("limiter window/ceiling exceeds storage");
        ceiling_ = requestedCeiling;
        half = halfWindow * scale;
        peakLength = 2 * half + 1;
        boxLength = half + 1;
        delay = 2 * half;
        head = tail = 0;
        clock = 0;
        firstIndex = secondIndex = cursor = 0;
        first.fill(1.f);
        second.fill(1.f);
        sumFirst = sumSecond = double(boxLength);
        reciprocal = 1. / double(boxLength);
        audio = {};
    }
    // Report the actual audio ring delay in samples; call after prepare.
    int latencySamples() const noexcept { return delay; }
    // Finite, distinct stereo sample references; no allocation or exceptions.
    void process(float &left, float &right) noexcept {
        audio[0][cursor] = left;
        audio[1][cursor] = right;
        const float peak = std::max(std::abs(left), std::abs(right));
        // A monotonic deque gives the current future-context peak in O(1)
        // amortized work. Advancing clock is local to this prepared stream.
        while (head != tail && clock >= std::uint64_t(peakLength) &&
               times[head] <= clock - std::uint64_t(peakLength))
            head = (head + 1) & (PeakCapacity - 1);
        while (head != tail && peaks[(tail - 1) & (PeakCapacity - 1)] <= peak)
            tail = (tail - 1) & (PeakCapacity - 1);
        peaks[tail] = peak;
        times[tail] = clock;
        tail = (tail + 1) & (PeakCapacity - 1);
        const float gain = peaks[head] > ceiling_ ? ceiling_ / peaks[head] : 1.f;
        // Cascade two finite boxcar windows on required gain, then apply it
        // to delayed audio. Double sums retain the original rounding policy.
        sumFirst += double(gain) - first[firstIndex];
        first[firstIndex] = gain;
        if (++firstIndex == boxLength)
            firstIndex = 0;
        const float average = static_cast<float>(sumFirst * reciprocal);
        sumSecond += double(average) - second[secondIndex];
        second[secondIndex] = average;
        if (++secondIndex == boxLength)
            secondIndex = 0;
        const float smoothed = static_cast<float>(sumSecond * reciprocal);
        const auto read = (cursor - std::size_t(delay)) & (AudioCapacity - 1);
        left = audio[0][read] * smoothed;
        right = audio[1][read] * smoothed;
        cursor = (cursor + 1) & (AudioCapacity - 1);
        ++clock;
    }

  private:
    float ceiling_ = ceiling;
    int half = 32, peakLength = 65, boxLength = 33, delay = 64, firstIndex = 0, secondIndex = 0;
    std::size_t head = 0, tail = 0, cursor = 0;
    std::uint64_t clock = 0;
    double sumFirst = 33, sumSecond = 33, reciprocal = 1. / 33.;
    std::array<float, PeakCapacity> peaks{};
    std::array<std::uint64_t, PeakCapacity> times{};
    std::array<float, WindowCapacity> first{}, second{};
    std::array<std::array<float, AudioCapacity>, 2> audio{};
};
} // namespace dsp_lab::runtime
