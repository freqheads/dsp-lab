// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>

namespace dsp_lab::runtime {

// Caller-defined integer time units. No wall clock, thread, implicit reset,
// wraparound, allocation, I/O or conversion between clock domains.
template<class Token, std::size_t Capacity>
class FixedEventClock final {
    static_assert(std::is_integral_v<Token>, "Event tokens must be integral");
    static_assert(Capacity > 0, "An event clock needs positive capacity");
public:
    struct Event { std::uint64_t at{}; Token token{}; };

    bool reset(std::uint64_t actualNow) noexcept {
        if (advancing_) return false;
        now_ = actualNow;
        size_ = 0;
        initialized_ = true;
        return true;
    }
    bool valid() const noexcept { return initialized_; }
    std::optional<std::uint64_t> now() const noexcept {
        return initialized_ ? std::optional<std::uint64_t>(now_) : std::nullopt;
    }
    std::size_t size() const noexcept { return size_; }
    static constexpr std::size_t capacity() noexcept { return Capacity; }
    bool scheduleAt(std::uint64_t at, Token token) noexcept {
        if (!initialized_ || at < now_ || size_ == Capacity) return false;
        events_[size_++] = {at, token};
        return true;
    }
    bool scheduleAfter(std::uint64_t delay, Token token) noexcept {
        if (!initialized_ || delay > std::numeric_limits<std::uint64_t>::max() - now_)
            return false;
        return scheduleAt(now_ + delay, token);
    }
    // Remove every matching token, preserving insertion order of survivors.
    std::size_t cancel(Token token) noexcept {
        std::size_t next = 0;
        for (std::size_t i = 0; i < size_; ++i)
            if (events_[i].token != token) events_[next++] = events_[i];
        const auto removed = size_ - next;
        size_ = next;
        return removed;
    }
    std::optional<Event> next() const noexcept {
        return size_ ? std::optional<Event>(events_[first()]) : std::nullopt;
    }
    // Visitor(event, stagedClock)->bool. The event is removed before delivery;
    // stagedClock.now()==event.at. The visitor may schedule/cancel events on
    // stagedClock, including same-time events, but must not reset/advance it or
    // mutate this clock through an external alias. Equal deadlines retain
    // insertion order. All due events through target are delivered inclusively.
    //
    // Failure (visitor, budget, time) preserves this clock. Visitor effects on
    // other owners are the caller's transaction responsibility. The required
    // budget bounds same-time recursive scheduling; no event is silently lost.
    template<class Visitor>
    bool advanceTo(std::uint64_t target, std::size_t budget, Visitor&& visitor) noexcept {
        if (!initialized_ || advancing_ || target < now_) return false;
        auto staged = *this;
        staged.advancing_ = true;
        for (;;) {
            if (!staged.size_) break;
            const auto index = staged.first();
            const auto event = staged.events_[index];
            if (event.at > target) break;
            if (!budget) return false;
            --budget;
            staged.now_ = event.at;
            for (auto i = index + 1; i < staged.size_; ++i)
                staged.events_[i - 1] = staged.events_[i];
            --staged.size_;
            if (!visitor(event, staged)) return false;
        }
        staged.now_ = target;
        staged.advancing_ = false;
        *this = staged;
        return true;
    }
    template<class Visitor>
    bool advanceBy(std::uint64_t elapsed, std::size_t budget, Visitor&& visitor) noexcept {
        if (!initialized_ || elapsed > std::numeric_limits<std::uint64_t>::max() - now_)
            return false;
        return advanceTo(now_ + elapsed, budget, static_cast<Visitor&&>(visitor));
    }
private:
    std::size_t first() const noexcept {
        std::size_t result = 0;
        for (std::size_t i = 1; i < size_; ++i)
            if (events_[i].at < events_[result].at) result = i;
        return result;
    }
    std::array<Event, Capacity> events_{};
    std::uint64_t now_{};
    std::size_t size_{};
    bool initialized_ = false, advancing_ = false;
};

} // namespace dsp_lab::runtime
