#include <dsp_lab/rt_bounded_worker.hpp>

#include "allocation_test_attributes.hpp"

#include <array>
#include <atomic>
#include <cfenv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>
#include <thread>
#if defined(_MSC_VER)
#include <malloc.h>
#endif

namespace allocations {
thread_local bool observe = false;
std::atomic<std::size_t> created{0}, destroyed{0};
void noteNew() noexcept { if (observe) created.fetch_add(1, std::memory_order_relaxed); }
void noteDelete(void* pointer) noexcept {
    if (observe && pointer) destroyed.fetch_add(1, std::memory_order_relaxed);
}
}

DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t bytes) {
    allocations::noteNew();
    if (void* pointer = std::malloc(bytes ? bytes : 1)) return pointer;
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* pointer) noexcept {
    allocations::noteDelete(pointer);
    std::free(pointer);
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* pointer) noexcept { ::operator delete(pointer); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* pointer, std::size_t) noexcept { ::operator delete(pointer); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* pointer, std::size_t) noexcept { ::operator delete(pointer); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new(std::size_t bytes, std::align_val_t alignment) {
    allocations::noteNew();
    void* pointer = nullptr;
#if defined(_MSC_VER)
    pointer = _aligned_malloc(bytes ? bytes : 1, static_cast<std::size_t>(alignment));
    if (pointer) return pointer;
#else
    if (posix_memalign(&pointer, static_cast<std::size_t>(alignment), bytes ? bytes : 1) == 0)
        return pointer;
#endif
    throw std::bad_alloc();
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* pointer, std::align_val_t) noexcept {
#if defined(_MSC_VER)
    allocations::noteDelete(pointer); _aligned_free(pointer);
#else
    ::operator delete(pointer);
#endif
}
DSP_LAB_TEST_ALLOCATION_NOINLINE void* operator new[](std::size_t bytes, std::align_val_t alignment) { return ::operator new(bytes, alignment); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* pointer, std::align_val_t alignment) noexcept { ::operator delete(pointer, alignment); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete(void* pointer, std::size_t, std::align_val_t alignment) noexcept { ::operator delete(pointer, alignment); }
DSP_LAB_TEST_ALLOCATION_NOINLINE void operator delete[](void* pointer, std::size_t, std::align_val_t alignment) noexcept { ::operator delete(pointer, alignment); }

namespace {
using namespace std::chrono_literals;

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        std::abort();
    }
}

void testAllocationObserver() {
    allocations::observe = true;
    void* pointer = ::operator new(16);
    ::operator delete(pointer);
    allocations::observe = false;
    require(allocations::created.load() == 1 && allocations::destroyed.load() == 1,
            "allocation observation negative control is active");
    allocations::created.store(0);
    allocations::destroyed.store(0);
}

// Generous watchdogs keep a broken concurrency contract from hanging the suite.
// These waits and their limits are not transport timing/latency measurements.
template <typename Predicate>
void await(Predicate predicate, const char* message,
           std::chrono::milliseconds pollDelay = 1ms) {
    const auto limit = std::chrono::steady_clock::now() + 5s;
    while (!predicate()) {
        require(std::chrono::steady_clock::now() < limit, message);
        std::this_thread::sleep_for(pollDelay);
    }
}

struct Request {
    std::uint32_t sequence = 0;
    std::array<std::uint32_t, 16> words{};
};
struct Response {
    std::uint32_t sequence = 0, checksum = 0;
};

Request requestFor(std::uint32_t sequence) {
    Request request;
    request.sequence = sequence;
    for (std::size_t i = 0; i < request.words.size(); ++i)
        request.words[i] = sequence * 2654435761u + static_cast<std::uint32_t>(i);
    return request;
}
std::uint32_t checksum(const Request& request) {
    std::uint32_t result = 0;
    for (auto word : request.words) result ^= word;
    return result;
}
struct Processor {
    bool operator()(const Request& request, Response& response) noexcept {
        response = {request.sequence, checksum(request)};
        return true;
    }
};

void testOrderedData() {
    using Worker = dsp_lab::rt::BoundedWorker<Request, Response, Processor, 8, 8>;
    Worker worker{Processor{}, 0us};
    require(worker.start(), "worker starts once");
    require(!worker.start(), "second start is rejected");
    std::uint32_t nextSubmit = 0, nextReceive = 0;
    constexpr std::uint32_t total = 2048;
    // Keep at most output capacity outstanding so this test exercises FIFO
    // wraparound without intentionally triggering response dropping.
    await([&] {
        // Amortize polling sleeps over bounded queue work instead of pacing
        // every individual payload by the scheduler's sleep granularity.
        for (unsigned step = 0; step < 8 && nextReceive != total; ++step) {
            if (nextSubmit != total && nextSubmit - nextReceive < 8) {
                const auto request = requestFor(nextSubmit);
                if (worker.trySubmit(request) == Worker::SubmitResult::accepted) ++nextSubmit;
            }
            Response response;
            if (worker.tryReceive(response) == Worker::ReceiveResult::received) {
                require(response.sequence == nextReceive, "responses preserve request order");
                require(response.checksum == checksum(requestFor(nextReceive)), "complete payload crosses both queues");
                ++nextReceive;
            }
        }
        return nextReceive == total;
    }, "ordered transfer watchdog", 3ms); // Deliberately exercise coalesced polling.
    worker.stop();
    const auto stats = worker.statistics();
    require(stats.submitted == total && stats.received == total && stats.processed == total,
            "ordered transfer counters match");
    require(stats.outputFullDrops == 0 && stats.processorErrors == 0, "ordered transfer has no loss");
}

struct Pause {
    std::atomic<bool> entered{false}, release{false};
};
struct PausedProcessor {
    Pause* pause;
    bool operator()(const Request& request, Response& response) noexcept {
        pause->entered.store(true, std::memory_order_release);
        while (!pause->release.load(std::memory_order_acquire)) std::this_thread::yield();
        response = {request.sequence, checksum(request)};
        return true;
    }
};

void testPausedWorkerAndFullQueues() {
    using Worker = dsp_lab::rt::BoundedWorker<Request, Response, PausedProcessor, 4, 2>;
    Pause pause;
    Worker worker{PausedProcessor{&pause}, 0us};
    require(worker.start(), "paused worker starts");
    require(worker.trySubmit(requestFor(0)) == Worker::SubmitResult::accepted, "first request enters");
    await([&] { return pause.entered.load(std::memory_order_acquire); }, "worker enters paused processor");
    require(!worker.discardPending(), "cannot discard a live worker's queues");
    Response unchanged{99, 123};
    require(worker.tryReceive(unchanged) == Worker::ReceiveResult::empty && unchanged.sequence == 99 && unchanged.checksum == 123,
            "starved receive leaves caller data unchanged");
    for (std::uint32_t i = 1; i < 4; ++i)
        require(worker.trySubmit(requestFor(i)) == Worker::SubmitResult::accepted, "remaining input capacity fills");

    allocations::observe = true;
    bool boundedResults = true;
    for (unsigned i = 0; i < 10000; ++i) {
        boundedResults = boundedResults && worker.trySubmit(requestFor(9)) == Worker::SubmitResult::inputFull;
        boundedResults = boundedResults && worker.tryReceive(unchanged) == Worker::ReceiveResult::empty;
    }
    allocations::observe = false;
    require(boundedResults, "full/starved callback paths return without worker progress");
    require(allocations::created.load() == 0 && allocations::destroyed.load() == 0,
            "full/starved callback paths allocate and delete nothing");
    pause.release.store(true, std::memory_order_release);
    await([&] { return worker.statistics().processed == 4; }, "worker continues despite full output");
    worker.stop();
    const auto stats = worker.statistics();
    require(stats.inputFull == 10000 && stats.emptyReceives == 10001, "full/starvation observations are counted");
    require(stats.published == 2 && stats.outputFullDrops == 2, "full output drops each new response without waiting");
    for (std::uint32_t i = 0; i < 2; ++i) {
        require(worker.tryReceive(unchanged) == Worker::ReceiveResult::received && unchanged.sequence == i,
                "oldest published responses survive output overflow and stop");
    }
    require(worker.tryReceive(unchanged) == Worker::ReceiveResult::empty, "overflow did not retain a hidden response");
}

struct SometimesFails {
    bool operator()(const Request& request, Response& response) noexcept {
        response = {request.sequence, 7};
        return request.sequence != 1;
    }
};

void testErrorsAndIdle() {
    using Worker = dsp_lab::rt::BoundedWorker<Request, Response, SometimesFails, 4, 4>;
    Worker worker{SometimesFails{}, 100us};
    require(worker.start(), "error worker starts");
    await([&] { return worker.statistics().idlePolls != 0; }, "input starvation is observable");
    for (std::uint32_t i = 0; i < 3; ++i)
        require(worker.trySubmit(requestFor(i)) == Worker::SubmitResult::accepted, "error test submits");
    await([&] { return worker.statistics().processed == 3; }, "error worker finishes");
    worker.stop();
    auto stats = worker.statistics();
    require(stats.processorErrors == 1 && stats.published == 2, "failed processor produces an error and no bogus response");
    Response response;
    require(worker.tryReceive(response) == Worker::ReceiveResult::received && response.sequence == 0, "first success is retained");
    require(worker.tryReceive(response) == Worker::ReceiveResult::received && response.sequence == 2, "worker advances after failure");
    require(worker.tryReceive(response) == Worker::ReceiveResult::empty, "failed result was not published");
}

void testStoppedLifecycleAndSuccessfulCopyAllocation() {
    using Worker = dsp_lab::rt::BoundedWorker<Request, Response, PausedProcessor, 4, 4>;
    Pause pause;
    Worker worker{PausedProcessor{&pause}, 0us};
    require(worker.trySubmit(requestFor(0)) == Worker::SubmitResult::stopped, "unstarted worker rejects requests");
    require(worker.discardPending(), "stopped queues may be discarded");
    worker.stop();
    require(worker.start(), "start after an idle stop is allowed");
    require(worker.trySubmit(requestFor(0)) == Worker::SubmitResult::accepted, "lifecycle first request enters");
    await([&] { return pause.entered.load(std::memory_order_acquire); }, "lifecycle worker is paused");
    const auto second = requestFor(1);
    allocations::observe = true;
    const auto submitted = worker.trySubmit(second);
    allocations::observe = false;
    require(submitted == Worker::SubmitResult::accepted, "successful submit copies a payload");
    worker.requestStop();
    require(!worker.start(), "stopped but unjoined worker cannot restart");
    pause.release.store(true, std::memory_order_release);
    worker.join();
    require(worker.statistics().processed == 1, "stop finishes active request without draining pending work");
    Response response;
    allocations::observe = true;
    const auto received = worker.tryReceive(response);
    const auto stopped = worker.trySubmit(second);
    allocations::observe = false;
    require(received == Worker::ReceiveResult::received && response.sequence == 0,
            "successful receive copies a payload after stop");
    require(stopped == Worker::SubmitResult::stopped, "stopped submission is observable");
    require(worker.start(), "joined worker restarts");
    await([&] { return worker.statistics().processed == 2; }, "restart processes retained request");
    worker.stop();
    require(worker.tryReceive(response) == Worker::ReceiveResult::received && response.sequence == 1,
            "restart retains pending queue order");
    pause.entered.store(false, std::memory_order_relaxed);
    pause.release.store(false, std::memory_order_relaxed);
    require(worker.start(), "worker can start for pending discard");
    require(worker.trySubmit(requestFor(2)) == Worker::SubmitResult::accepted, "discard response enters");
    await([&] { return pause.entered.load(std::memory_order_acquire); }, "discard processor is paused");
    require(worker.trySubmit(requestFor(3)) == Worker::SubmitResult::accepted, "discard pending request enters");
    worker.requestStop();
    pause.release.store(true, std::memory_order_release);
    worker.join();
    require(worker.discardPending(), "stopped joined queues discard");
    require(worker.tryReceive(response) == Worker::ReceiveResult::empty, "discard removes retained response");
    require(worker.statistics().processed == 3, "discard preserves cumulative counters");
    const auto priorIdle = worker.statistics().idlePolls;
    require(worker.start(), "worker restarts after discard");
    await([&] { return worker.statistics().idlePolls != priorIdle; }, "discarded input leaves worker idle");
    worker.stop();
    require(worker.statistics().processed == 3, "discard removes pending input before restart");
    worker.stop(); // Idempotent; destruction will also stop/join outside callback.
    require(allocations::created.load() == 0 && allocations::destroyed.load() == 0,
            "all callback paths allocate and delete nothing");
}

struct FpProcessor {
    bool operator()(const unsigned&, unsigned& response) noexcept {
        if (std::fesetround(FE_UPWARD) != 0) return false;
        response = static_cast<unsigned>(std::fegetround());
        return true;
    }
};

void testExplicitWorkerFpOwnership() {
    const int original = std::fegetround();
    require(std::fesetround(FE_DOWNWARD) == 0, "caller rounding can be configured");
    using Worker = dsp_lab::rt::BoundedWorker<unsigned, unsigned, FpProcessor, 1, 1>;
    Worker worker{FpProcessor{}, 0us};
    require(worker.start(), "FP worker starts");
    require(worker.trySubmit(0) == Worker::SubmitResult::accepted, "FP job enters");
    await([&] { return worker.statistics().processed == 1; }, "FP job finishes");
    worker.stop();
    unsigned result = 0;
    require(worker.tryReceive(result) == Worker::ReceiveResult::received && result == static_cast<unsigned>(FE_UPWARD),
            "processor explicitly owns worker rounding policy");
    require(std::fegetround() == FE_DOWNWARD, "worker does not change caller FP environment");
    require(std::fesetround(original) == 0, "caller rounding restored");
}

void testInvalidPolling() {
    bool rejected = false;
    try {
        dsp_lab::rt::BoundedWorker<Request, Response, Processor, 1, 1> worker{Processor{}, -1us};
    } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "negative polling interval is rejected before thread creation");
}
}

int main() {
    testAllocationObserver();
    testOrderedData();
    testPausedWorkerAndFullQueues();
    testErrorsAndIdle();
    testStoppedLifecycleAndSuccessfulCopyAllocation();
    testExplicitWorkerFpOwnership();
    testInvalidPolling();
    std::cout << "bounded worker contracts passed; callback allocations/deletions 0/0\n";
}
