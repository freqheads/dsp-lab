// Optional actual-thread diagnostic observations. SPDX-License-Identifier: MIT
#pragma once
#include <dsp_lab/runtime_profile.hpp>
#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <limits>
#if defined(__linux__)
#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>
#elif defined(__APPLE__)
#include <pthread.h>
#endif

namespace dsp_lab::profile {

// IDs are observations, not portable identities or lifetime tokens. In
// particular, an invalid CPU is -1, never a fabricated CPU0 or process ID.
struct ThreadObservation {
    std::uint64_t thread_id = 0;
    int cpu_id = -1;
    bool thread_id_valid = false, cpu_id_valid = false;
    int thread_id_error = ENOTSUP, cpu_id_error = ENOTSUP;
};

// Worker-only snapshot of an EXPLICIT observed Linux TID. Each query can fail
// separately. The fixed list is complete only when affinity_valid is true.
struct LinuxThreadSchedule {
    static constexpr std::size_t affinity_capacity = 1024;
    std::uint64_t thread_id = 0;
    int policy = -1, priority = -1;
    std::array<std::uint32_t, affinity_capacity> allowed_cpus{};
    std::size_t allowed_cpu_count = 0;
    bool policy_valid = false, priority_valid = false, affinity_valid = false;
    int policy_error = ENOTSUP, priority_error = ENOTSUP, affinity_error = ENOTSUP;
};

namespace thread_observation_detail {
struct NativeQueries {
    int thread_id(std::uint64_t& value) const noexcept {
#if defined(__linux__) && defined(SYS_gettid)
        const auto result = ::syscall(SYS_gettid);
        if (result <= 0) return errno ? errno : EIO;
        value = std::uint64_t(result); return 0;
#elif defined(__APPLE__)
        const auto error = ::pthread_threadid_np(nullptr, &value);
        return error ? error : value ? 0 : EIO;
#else
        (void)value; return ENOTSUP;
#endif
    }
    int cpu_id(int& value) const noexcept {
#if defined(__linux__) && defined(CPU_SETSIZE)
        const int result = ::sched_getcpu();
        if (result < 0) return errno ? errno : EIO;
        value = result; return 0;
#else
        (void)value; return ENOTSUP;
#endif
    }
    int policy(std::uint64_t tid, int& value) const noexcept {
#if defined(__linux__)
        const int result = ::sched_getscheduler(static_cast<pid_t>(tid));
        if (result < 0) return errno ? errno : EIO;
        value = result; return 0;
#else
        (void)tid; (void)value; return ENOTSUP;
#endif
    }
    int priority(std::uint64_t tid, int& value) const noexcept {
#if defined(__linux__)
        sched_param param{};
        if (::sched_getparam(static_cast<pid_t>(tid), &param) != 0) return errno ? errno : EIO;
        value = param.sched_priority; return 0;
#else
        (void)tid; (void)value; return ENOTSUP;
#endif
    }
    int affinity(std::uint64_t tid, std::uint32_t* values, std::size_t capacity, std::size_t& count) const noexcept {
#if defined(__linux__) && defined(CPU_SETSIZE) && defined(CPU_ZERO) && defined(CPU_ISSET)
        cpu_set_t mask; CPU_ZERO(&mask);
        if (::sched_getaffinity(static_cast<pid_t>(tid), sizeof mask, &mask) != 0) return errno ? errno : EIO;
        for (unsigned cpu = 0; cpu < CPU_SETSIZE; ++cpu) if (CPU_ISSET(cpu, &mask)) {
            if (count == capacity) { count = 0; return EOVERFLOW; }
            values[count++] = cpu;
        }
        return 0;
#else
        (void)tid; (void)values; (void)capacity; (void)count; return ENOTSUP;
#endif
    }
};

// Internal injectable queries make failure/unsupported contracts testable
// without changing the current thread, scheduler, affinity or any OS policy.
template<class Queries> ThreadObservation current(Queries& queries) noexcept {
    const int saved = errno; ThreadObservation result; std::uint64_t tid = 0; int cpu = -1;
    errno = 0; const int tidError = queries.thread_id(tid);
    result.thread_id_error = tidError > 0 ? tidError : (tidError || !tid ? EIO : 0);
    result.thread_id_valid = result.thread_id_error == 0;
    if (result.thread_id_valid) result.thread_id = tid;
    errno = 0; const int cpuError = queries.cpu_id(cpu);
    result.cpu_id_error = cpuError > 0 ? cpuError : (cpuError || cpu < 0 ? EIO : 0);
    result.cpu_id_valid = result.cpu_id_error == 0;
    if (result.cpu_id_valid) result.cpu_id = cpu;
    errno = saved; return result;
}
template<class Queries> LinuxThreadSchedule schedule(std::uint64_t observedTid, Queries& queries) noexcept {
    const int saved = errno; LinuxThreadSchedule result; result.thread_id = observedTid;
    // Linux TIDs use positive pid_t values; zero would query the CALLING
    // worker instead of the observed callback, and negative values are invalid.
    if (!observedTid || observedTid > std::uint64_t(std::numeric_limits<std::int32_t>::max())) {
        result.policy_error = result.priority_error = result.affinity_error = EINVAL;
        errno = saved; return result;
    }
    errno = 0; result.policy_error = queries.policy(observedTid, result.policy);
    result.policy_valid = result.policy_error == 0;
    if (!result.policy_valid) { result.policy = -1; if (result.policy_error < 0) result.policy_error = EIO; }
    errno = 0; result.priority_error = queries.priority(observedTid, result.priority);
    result.priority_valid = result.priority_error == 0;
    if (!result.priority_valid) { result.priority = -1; if (result.priority_error < 0) result.priority_error = EIO; }
    errno = 0; result.affinity_error = queries.affinity(observedTid, result.allowed_cpus.data(), result.affinity_capacity, result.allowed_cpu_count);
    if (!result.affinity_error && result.allowed_cpu_count > result.affinity_capacity) result.affinity_error = EOVERFLOW;
    result.affinity_valid = result.affinity_error == 0;
    if (!result.affinity_valid) { result.allowed_cpu_count = 0; if (result.affinity_error < 0) result.affinity_error = EIO; }
    errno = saved; return result;
}
} // namespace thread_observation_detail

// CALLBACK DIAGNOSTIC ONLY: noexcept, no C++ allocation, locks, retries, clocks
// or I/O. OS queries may enter the kernel and add unbounded diagnostic overhead;
// this is not a hard-RT primitive. Capture at actual callback boundaries and
// use existing ThreadClock/Session for elapsed/thread-CPU statistics separately.
inline ThreadObservation observe_current_thread() noexcept {
    thread_observation_detail::NativeQueries queries;
    return thread_observation_detail::current(queries);
}

// WORKER ONLY, explicit observed TID. Read-only; never changes priority,
// scheduling or affinity. Fields are separate queries, not an atomic snapshot.
// A thread can exit or a TID can be reused before a worker looks it up.
inline LinuxThreadSchedule observe_linux_thread_schedule(std::uint64_t observed_tid) noexcept {
    thread_observation_detail::NativeQueries queries;
    return thread_observation_detail::schedule(observed_tid, queries);
}

// WORKER serialization only. Reuses the existing profile JSON helpers and
// writes to a caller-owned stream; no new report/queue/file lifecycle exists.
// As with Session snapshots, use a classic-locale stream for JSON numbers.
inline void write_thread_observation_json(std::ostream& out, const ThreadObservation& value) {
    out << "{\"thread_id\":";
    if (value.thread_id_valid) out << value.thread_id; else out << "null";
    out << ",\"cpu_id\":";
    if (value.cpu_id_valid) out << value.cpu_id; else jsonNumber(out, 0., false);
    out << ",\"thread_id_valid\":" << (value.thread_id_valid ? "true" : "false")
        << ",\"cpu_id_valid\":" << (value.cpu_id_valid ? "true" : "false")
        << ",\"thread_id_error\":" << value.thread_id_error << ",\"cpu_id_error\":" << value.cpu_id_error << '}';
}
inline void write_linux_thread_schedule_json(std::ostream& out, const LinuxThreadSchedule& value) {
    const bool affinityValid = value.affinity_valid && value.allowed_cpu_count <= value.affinity_capacity;
    out << "{\"thread_id\":" << value.thread_id << ",\"policy\":";
    if (value.policy_valid) out << value.policy; else jsonNumber(out, 0., false);
    out << ",\"priority\":";
    if (value.priority_valid) out << value.priority; else jsonNumber(out, 0., false);
    out << ",\"allowed_cpus\":";
    if (!affinityValid) jsonNumber(out, 0., false);
    else { out << '['; for (std::size_t i = 0; i < value.allowed_cpu_count; ++i) { if (i) out << ','; out << value.allowed_cpus[i]; } out << ']'; }
    out << ",\"policy_valid\":" << (value.policy_valid ? "true" : "false")
        << ",\"priority_valid\":" << (value.priority_valid ? "true" : "false")
        << ",\"affinity_valid\":" << (affinityValid ? "true" : "false")
        << ",\"policy_error\":" << value.policy_error << ",\"priority_error\":" << value.priority_error
        << ",\"affinity_error\":" << (value.allowed_cpu_count > value.affinity_capacity ? EOVERFLOW : value.affinity_error) << '}';
}
} // namespace dsp_lab::profile
