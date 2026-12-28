// SPDX-License-Identifier: MIT
#pragma once

#include <dsp_lab/rt_spsc_queue.hpp>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>

namespace dsp_lab::rt {

// Optional polling transport, not an audio renderer or a deadline guarantee.
// Exactly one callback-side producer and one callback-side consumer are allowed.
// Both must be quiescent for construction, start, requestStop, join, stop,
// discardPending and destruction. The owned processor is invoked only by the
// worker. See docs/api/bounded-worker.md for lifecycle and FP ownership.
template <typename Request, typename Response, typename Processor,
          std::size_t InputCapacity, std::size_t OutputCapacity>
class BoundedWorker final {
    static_assert(std::is_trivially_copyable_v<Request> &&
                  std::is_trivially_copyable_v<Response>,
                  "BoundedWorker requires trivially copyable payloads");
    static_assert(std::is_nothrow_default_constructible_v<Request> &&
                  std::is_nothrow_default_constructible_v<Response>,
                  "BoundedWorker payload storage must be nothrow default constructible");
    static_assert(!std::is_reference_v<Processor>,
                  "BoundedWorker owns its processor by value");
    static_assert(std::is_nothrow_invocable_r_v<bool, Processor&,
                                               const Request&, Response&>,
                  "BoundedWorker processor must be bool(const Request&, Response&) noexcept");
    static_assert(std::atomic<std::size_t>::is_always_lock_free,
                  "BoundedWorker requires always-lock-free size_t atomics");

public:
    enum class SubmitResult { accepted, inputFull, stopped };
    enum class ReceiveResult { received, empty };

    // Independent observations, not a transaction across counters. Counters
    // wrap modulo size_t. Empty observations are not elapsed-time measurements.
    struct Statistics {
        std::size_t submitted, inputFull, stoppedSubmissions;
        std::size_t received, emptyReceives;
        std::size_t processed, published, outputFullDrops, processorErrors;
        std::size_t idlePolls;
    };

    explicit BoundedWorker(Processor processor,
                           std::chrono::microseconds idlePoll = std::chrono::microseconds{100})
        : processor_(std::move(processor)), idlePoll_(idlePoll) {
        if (idlePoll_.count() < 0)
            throw std::invalid_argument("BoundedWorker idle poll must be nonnegative");
    }

    ~BoundedWorker() { stop(); }
    BoundedWorker(const BoundedWorker&) = delete;
    BoundedWorker& operator=(const BoundedWorker&) = delete;
    BoundedWorker(BoundedWorker&&) = delete;
    BoundedWorker& operator=(BoundedWorker&&) = delete;

    // Suspended/control thread only. Queues and counters survive restart.
    // Thread creation failures propagate, leaving this object stopped.
    bool start() {
        if (worker_.joinable()) return false;
        running_.store(1, std::memory_order_release);
        try {
            worker_ = std::thread([this] { run(); });
        } catch (...) {
            running_.store(0, std::memory_order_release);
            throw;
        }
        return true;
    }

    // Suspended/control thread only; does not interrupt an active processor.
    void requestStop() noexcept { running_.store(0, std::memory_order_release); }

    // Suspended/control thread only. Request stop first, or this may wait forever.
    void join() {
        if (worker_.joinable()) worker_.join();
    }

    void stop() {
        requestStop();
        join();
    }

    // Suspended/control thread only, after join. No counters are reset.
    // False means a worker still needs joining; queues remain unchanged.
    bool discardPending() noexcept {
        if (worker_.joinable()) return false;
        while (requests_.tryPeek()) requests_.consume();
        while (responses_.tryPeek()) responses_.consume();
        return true;
    }

    // Producer only. One state observation, one reservation, one fixed-size
    // byte copy on success. No retry, allocation, lock, wait or wake syscall.
    SubmitResult trySubmit(const Request& request) noexcept {
        if (!running_.load(std::memory_order_acquire)) {
            stoppedSubmissions_.increment();
            return SubmitResult::stopped;
        }
        auto* slot = requests_.tryReserve();
        if (!slot) {
            inputFull_.increment();
            return SubmitResult::inputFull;
        }
        std::memcpy(slot, &request, sizeof(Request));
        requests_.publish();
        submitted_.increment();
        return SubmitResult::accepted;
    }

    // Consumer only. Already-published responses remain readable after stop.
    // Empty leaves response unchanged. There is no hidden output hold/backlog.
    ReceiveResult tryReceive(Response& response) noexcept {
        const auto* slot = responses_.tryPeek();
        if (!slot) {
            emptyReceives_.increment();
            return ReceiveResult::empty;
        }
        std::memcpy(&response, slot, sizeof(Response));
        responses_.consume();
        received_.increment();
        return ReceiveResult::received;
    }

    Statistics statistics() const noexcept {
        return {submitted_.load(), inputFull_.load(), stoppedSubmissions_.load(),
                received_.load(), emptyReceives_.load(), processed_.load(),
                published_.load(), outputFullDrops_.load(), processorErrors_.load(),
                idlePolls_.load()};
    }

private:
    // Every counter has exactly one writing actor. Load/store avoids a CAS or
    // fetch-add retry loop on architectures without a single-instruction RMW.
    struct Counter {
        void increment() noexcept {
            value.store(value.load(std::memory_order_relaxed) + std::size_t{1},
                        std::memory_order_relaxed);
        }
        std::size_t load() const noexcept { return value.load(std::memory_order_relaxed); }
        std::atomic<std::size_t> value{0};
    };

    void run() {
        while (running_.load(std::memory_order_acquire)) {
            const auto* request = requests_.tryPeek();
            if (!request) {
                idlePolls_.increment();
                if (idlePoll_.count()) std::this_thread::sleep_for(idlePoll_);
                else std::this_thread::yield();
                continue;
            }
            Response response{};
            const bool success = processor_(*request, response);
            requests_.consume();
            if (!success) {
                processorErrors_.increment();
            } else if (auto* slot = responses_.tryReserve()) {
                std::memcpy(slot, &response, sizeof(Response));
                responses_.publish();
                published_.increment();
            } else {
                outputFullDrops_.increment();
            }
            processed_.increment();
        }
    }

    Processor processor_;
    const std::chrono::microseconds idlePoll_;
    SpscQueue<Request, InputCapacity> requests_;
    SpscQueue<Response, OutputCapacity> responses_;
    std::atomic<std::size_t> running_{0};
    std::thread worker_;
    Counter submitted_, inputFull_, stoppedSubmissions_;
    Counter received_, emptyReceives_;
    Counter processed_, published_, outputFullDrops_, processorErrors_, idlePolls_;
};

} // namespace dsp_lab::rt
