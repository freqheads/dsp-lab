// SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_event_clock.hpp>
#include <iostream>
int main() {
    dsp_lab::runtime::FixedEventClock<unsigned, 4> clock;
    if (!clock.reset(100) || !clock.scheduleAfter(6, 7)) return 1;
    return clock.advanceTo(110, 4, [](const auto& event, auto&) noexcept {
        std::cout << "event " << event.token << " at " << event.at << '\n';
        return true;
    }) ? 0 : 1;
}
