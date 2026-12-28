#include <dsp_lab/benchmark.hpp>
#include <dsp_lab/callback_cadence.hpp>
#include <chrono>
#include <cstdint>
#include <iostream>

int main() {
    using dsp_lab::benchmark::CallbackCadence;
    using Clock = CallbackCadence::Clock;
    using namespace std::chrono;
    CallbackCadence cadence(duration_cast<Clock::duration>(milliseconds{5}), Clock::now());
    volatile std::uint64_t value = 1;
    for (int i = 0; i < 3; ++i) {
        const auto release = cadence.wait(); // Outside the measured operation.
        const auto cost = dsp_lab::benchmark::measure_batch([&] { value = value * 1664525u + 1013904223u; }, 0, 1);
        const auto completed = Clock::now(); // Separate absolute completion observation.
        const auto ns = [](auto duration) { return duration_cast<nanoseconds>(duration).count(); };
        std::cout << release.index << ' ' << ns(release.scheduled.time_since_epoch())
                  << ' ' << ns(release.actual.time_since_epoch()) << ' ' << ns(release.lateness)
                  << ' ' << ns(release.deadline.time_since_epoch()) << ' ' << ns(completed.time_since_epoch())
                  << ' ' << cost.wallSeconds << ' ' << cost.cpuSeconds << '\n';
    }
    // After a caller-owned intentional pause, explicitly rebase before resuming:
    cadence.rebase(Clock::now());
    return value == 0; // Consume synthetic work; no performance/real-time gate.
}
