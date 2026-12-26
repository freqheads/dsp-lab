// Diagnostic identity capture, worker lookup/serialization. SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_thread_observation.hpp>
#include <iostream>
int main() {
    // In a consumer, capture only on the actual host callback. This standalone
    // example observes main(), not an audio-device or installed-host thread.
    const auto clock = dsp_lab::profile::ThreadClock::now();
    const auto observed = dsp_lab::profile::observe_current_thread();
    // Transfer the owned observation through the consumer's existing profiler
    // transport. The following lookup and serialization belong to its worker.
    const auto schedule = dsp_lab::profile::observe_linux_thread_schedule(
        observed.thread_id_valid ? observed.thread_id : 0);
    std::cout << "{\"schema\":\"dsp-lab-thread-observation-example-v1\",\"thread\":";
    dsp_lab::profile::write_thread_observation_json(std::cout, observed);
    std::cout << ",\"schedule\":";
    dsp_lab::profile::write_linux_thread_schedule_json(std::cout, schedule);
    std::cout << ",\"thread_cpu_clock_valid\":" << (clock.cpuValid ? "true" : "false")
              << ",\"performance_run\":false}\n";
}
