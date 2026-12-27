// Actual IDs and injected read-only query failures. SPDX-License-Identifier: MIT
#include <dsp_lab/runtime_thread_observation.hpp>
#include "allocation_test_attributes.hpp"
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <new>
#include <sstream>
#include <thread>
#include <type_traits>

namespace {
thread_local bool callback = false;
thread_local std::uint64_t allocations = 0, frees = 0;
unsigned checks = 0;
void check(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
struct Queries {
    std::uint64_t tid = (std::uint64_t(1) << 60) + 37;
    int cpu = 17, tid_error = 0, cpu_error = 0, policy_error = 0, priority_error = 0, affinity_error = 0;
    std::uint64_t policy_tid = 0, priority_tid = 0, affinity_tid = 0;
    bool overflow = false;
    int thread_id(std::uint64_t& value) noexcept { errno = ERANGE; value = tid; return tid_error; }
    int cpu_id(int& value) noexcept { errno = ERANGE; value = cpu; return cpu_error; }
    int policy(std::uint64_t value, int& output) noexcept { policy_tid = value; output = 2; errno = ERANGE; return policy_error; }
    int priority(std::uint64_t value, int& output) noexcept { priority_tid = value; output = 31; errno = ERANGE; return priority_error; }
    int affinity(std::uint64_t value, std::uint32_t* output, std::size_t capacity, std::size_t& count) noexcept {
        affinity_tid = value; errno = ERANGE;
        if (overflow) { count = capacity + 1; return 0; }
        output[0] = 2; output[1] = 65; output[2] = 511; count = 3; return affinity_error;
    }
};
} // namespace
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t size) {
    if (callback) ++allocations;
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* p) noexcept { if (callback && p) ++frees; std::free(p); }
void* operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void* p) noexcept { ::operator delete(p); }
void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

int main(int argc, char** argv) {
    try {
        using namespace dsp_lab::profile;
        check(argc == 2, "need owned sidecar test directory");
        static_assert(noexcept(observe_current_thread()), "callback capture cannot throw");
        static_assert(noexcept(observe_linux_thread_schedule(1)), "worker query returns validity/errors");
        static_assert(std::is_trivially_copyable<ThreadObservation>::value, "detached value snapshot");
        // Positive control demonstrates that the callback C++ hook is active.
        callback = true;
        void* (*volatile allocate)(std::size_t) = &::operator new;
        void* positive = allocate(32); ::operator delete(positive);
        callback = false;
        check(allocations == 1 && frees == 1, "allocation hook positive control");
        allocations = frees = 0;
        errno = EDOM; callback = true;
        const auto actual = observe_current_thread();
        callback = false;
        check(errno == EDOM, "actual capture changed caller errno");
        check(!allocations && !frees, "actual callback capture allocated/deleted C++ storage");
#if defined(__linux__) && defined(SYS_gettid)
        check(actual.thread_id_valid && actual.thread_id == std::uint64_t(::syscall(SYS_gettid)), "actual Linux TID");
#elif defined(__APPLE__)
        std::uint64_t native = 0; check(::pthread_threadid_np(nullptr,&native) == 0, "native Mac TID control");
        check(actual.thread_id_valid && actual.thread_id == native, "actual Mac TID");
        check(!actual.cpu_id_valid && actual.cpu_id == -1 && actual.cpu_id_error == ENOTSUP, "Mac CPU must be unavailable");
#else
        check(!actual.thread_id_valid && !actual.cpu_id_valid && actual.thread_id == 0 && actual.cpu_id == -1, "unsupported platform fabricated identity");
#endif
        check(actual.thread_id_valid ? actual.thread_id > 0 && !actual.thread_id_error : actual.thread_id_error > 0, "TID validity/error");
        check(actual.cpu_id_valid ? actual.cpu_id >= 0 && !actual.cpu_id_error : actual.cpu_id == -1 && actual.cpu_id_error > 0, "CPU validity/error");
        ThreadObservation other;
        std::thread thread([&] { other = observe_current_thread(); }); thread.join();
        if (actual.thread_id_valid && other.thread_id_valid) check(actual.thread_id != other.thread_id, "different live threads shared a native ID");

        Queries fake; errno = EDOM; callback = true;
        const auto injected = thread_observation_detail::current(fake); callback = false;
        check(injected.thread_id_valid && injected.thread_id == fake.tid && injected.cpu_id_valid && injected.cpu_id == 17, "injected exact IDs");
        check(errno == EDOM && !allocations && !frees, "injected callback side effects");
        fake.cpu = 0; check(thread_observation_detail::current(fake).cpu_id_valid, "real CPU0 must remain distinguishable from unavailable");
        fake.tid_error = EACCES; fake.cpu_error = ENOTSUP;
        const auto unavailable = thread_observation_detail::current(fake);
        check(!unavailable.thread_id_valid && unavailable.thread_id == 0 && unavailable.thread_id_error == EACCES &&
              !unavailable.cpu_id_valid && unavailable.cpu_id == -1 && unavailable.cpu_id_error == ENOTSUP, "failed query leaked injected IDs");
        fake.tid_error = fake.cpu_error = 0; fake.tid = 0; fake.cpu = -1;
        const auto malformed = thread_observation_detail::current(fake);
        check(!malformed.thread_id_valid && !malformed.cpu_id_valid && malformed.thread_id_error == EIO && malformed.cpu_id_error == EIO,
              "successful malformed backend fabricated identity");

        Queries scheduleQueries; errno = EDOM;
        const auto schedule = thread_observation_detail::schedule(1234,scheduleQueries);
        check(errno == EDOM && schedule.policy_valid && schedule.priority_valid && schedule.affinity_valid, "schedule validity/errno");
        check(scheduleQueries.policy_tid == 1234 && scheduleQueries.priority_tid == 1234 && scheduleQueries.affinity_tid == 1234,
              "schedule substituted current worker TID");
        check(schedule.policy == 2 && schedule.priority == 31 && schedule.allowed_cpu_count == 3 && schedule.allowed_cpus[2] == 511, "schedule payload");
        scheduleQueries.policy_error = EPERM; scheduleQueries.priority_error = ESRCH;
        const auto partial = thread_observation_detail::schedule(1234,scheduleQueries);
        check(!partial.policy_valid && partial.policy_error == EPERM && !partial.priority_valid && partial.priority_error == ESRCH &&
              partial.affinity_valid && partial.allowed_cpu_count == 3, "partial schedule failures hidden");
        scheduleQueries.affinity_error = ENOTSUP;
        const auto failed = thread_observation_detail::schedule(1234,scheduleQueries);
        check(!failed.affinity_valid && failed.allowed_cpu_count == 0 && failed.affinity_error == ENOTSUP, "affinity failure retained partial list");
        scheduleQueries.affinity_error = 0; scheduleQueries.overflow = true;
        const auto overflow = thread_observation_detail::schedule(1234,scheduleQueries);
        check(!overflow.affinity_valid && overflow.affinity_error == EOVERFLOW && !overflow.allowed_cpu_count, "affinity overflow silently truncated");
        Queries noQueries;
        const auto zero = thread_observation_detail::schedule(0,noQueries);
        const auto huge = thread_observation_detail::schedule(std::numeric_limits<std::uint64_t>::max(),noQueries);
        check(!zero.policy_valid && zero.policy_error == EINVAL && !huge.affinity_valid && huge.affinity_error == EINVAL &&
              !noQueries.policy_tid && !noQueries.priority_tid && !noQueries.affinity_tid, "invalid TID queried caller or wrapped");
        const auto nativeSchedule = observe_linux_thread_schedule(actual.thread_id);
#if !defined(__linux__)
        if (actual.thread_id && actual.thread_id <= std::uint64_t(std::numeric_limits<std::int32_t>::max()))
            check(!nativeSchedule.policy_valid && nativeSchedule.policy_error == ENOTSUP && !nativeSchedule.affinity_valid, "unsupported Linux scheduling fabricated success");
#endif
        check(nativeSchedule.thread_id == actual.thread_id, "native schedule lost requested identity");
        Session<2,1,8> session;
        unsigned observedContext = 0;
        callback = true;
        { auto scope = session.audio(128,44100); const auto here = observe_current_thread();
          observedContext = here.cpu_id_valid ? 1U : 0U;
          scope.context(observedContext,{{here.cpu_id_valid ? double(here.cpu_id) : -1.}}); }
        callback = false; session.drain();
        check(session.stats(Role::audioCallback,observedContext).samples == 1, "existing profile Session composition");
        check(!allocations && !frees, "capture/Session callback allocated or freed C++ storage");
        check(session.sessionIdentifier().empty(), "unconfigured session fabricated ID");
        check(!session.writeSidecarJson("{}") && session.reportErrorCount() == 1, "pre-configure sidecar failure not explicit");
        Session<2,1,8>::Config config; config.directory = argv[1]; config.buildTag = "thread-observation-test";
        config.contextNames = {{"unknown-cpu","observed-cpu"}}; config.settingNames = {{"cpu"}};
        config.retainedWindows = 1; session.configure(config);
        std::ostringstream metadata; metadata.imbue(std::locale::classic()); metadata << "{\"thread\":";
        write_thread_observation_json(metadata,actual); metadata << ",\"schedule\":";
        write_linux_thread_schedule_json(metadata,nativeSchedule); metadata << '}';
        check(!session.sessionIdentifier().empty() && session.writeSidecarJson(metadata.str()), "configured sidecar write failed");
        const auto sidecar = config.directory / (session.sessionIdentifier()+"-metadata.jsonl");
        auto read = [&] { std::ifstream file(sidecar,std::ios::binary); return std::string(std::istreambuf_iterator<char>(file),{}); };
        check(read() == metadata.str()+"\n", "sidecar byte/newline identity");
        check(session.writeSidecarJson("{\"replacement\":true}") && read() == "{\"replacement\":true}\n", "sidecar did not overwrite fixed file");
        const auto oldSidecar = read(); const auto oldErrors = session.reportErrorCount();
        check(!session.writeSidecarJson(std::string(session.maximumSidecarBytes,'x')) && !session.writeSidecarJson("") &&
              session.reportErrorCount() == oldErrors+2 && read() == oldSidecar, "sidecar byte bound/failed write changed old data");
        std::string boundary = "{\"pad\":\"";
        boundary.append(session.maximumSidecarBytes-1-boundary.size()-2,'x'); boundary += "\"}";
        check(boundary.size()+1 == session.maximumSidecarBytes && session.writeSidecarJson(boundary) &&
              std::filesystem::file_size(sidecar) == session.maximumSidecarBytes, "inclusive sidecar byte bound");
        check(session.writeSidecarJson(metadata.str()), "final sidecar restore");
        std::size_t sidecars = 0;
        for (const auto& entry : std::filesystem::directory_iterator(config.directory))
            if (entry.path().extension() == ".jsonl") ++sidecars;
        check(sidecars == 1, "sidecar filenames grew without bound");
        Session<2,1,8> blocked; auto blockedConfig = config; blockedConfig.directory /= "owned-regular-file";
        { std::ofstream file(blockedConfig.directory); file << "owned blocker"; }
        blocked.configure(blockedConfig);
        check(!blocked.writeSidecarJson("{}") && blocked.reportErrorCount() == 1, "sidecar IO failure not counted");
        std::filesystem::remove(blockedConfig.directory);
        callback = true; { auto scope = session.audio(128,44100); scope.context(0,{{-1.}}); } callback = false;
        check(!allocations && !frees, "sidecar state changed later callback allocation behavior");
        session.finish();

        std::cout << "{\"schema\":\"dsp-lab-thread-observation-contracts-v1\",\"checks\":" << checks
                  << ",\"callback_allocations\":" << allocations << ",\"callback_frees\":" << frees << ",\"actual\":";
        write_thread_observation_json(std::cout,actual);
        std::cout << ",\"injected\":"; write_thread_observation_json(std::cout,injected);
        std::cout << ",\"unavailable\":"; write_thread_observation_json(std::cout,unavailable);
        std::cout << ",\"schedule\":"; write_linux_thread_schedule_json(std::cout,schedule);
        std::cout << ",\"failed_schedule\":"; write_linux_thread_schedule_json(std::cout,failed);
        std::cout << ",\"native_schedule\":"; write_linux_thread_schedule_json(std::cout,nativeSchedule);
        std::cout << ",\"single_bounded_sidecar\":true,\"sidecar_errors\":" << session.reportErrorCount()
                  << ",\"performance_run\":false}\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
