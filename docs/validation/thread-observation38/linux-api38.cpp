// Cross-compile-only Linux ABI/prototype proof. No device execution.
#include <dsp_lab/runtime_thread_observation.hpp>
#if !defined(__linux__) || !defined(SYS_gettid) || !defined(CPU_SETSIZE)
#error Linux_actual_TID_and_CPU_query_APIs_must_be_available
#endif
extern "C" void observe_actual_callback_identity(dsp_lab::profile::ThreadObservation* output) noexcept {
    *output = dsp_lab::profile::observe_current_thread();
}
extern "C" void observe_explicit_callback_schedule(std::uint64_t observed_tid,
    dsp_lab::profile::LinuxThreadSchedule* output) noexcept {
    *output = dsp_lab::profile::observe_linux_thread_schedule(observed_tid);
}
