#pragma once

#include <atomic>
#include <memory>
#include <utility>

namespace dsp_lab::rt {

// One worker owns the object; one real-time reader may borrow it. This protects
// lifetime only: the consumer must separately synchronize accesses to T's data.
// The worker must outlive every Lease, and both actors must be quiescent before
// destruction. See docs/RT_RESOURCE.md for the complete ownership contract.
template <typename T>
class SpscResource final {
    static_assert(std::atomic<T*>::is_always_lock_free,
                  "SpscResource requires always-lock-free pointer atomics");
    static_assert(std::atomic<bool>::is_always_lock_free,
                  "SpscResource requires always-lock-free bool atomics");

public:
    class Lease final {
    public:
        Lease() noexcept = default;
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;

        Lease(Lease&& other) noexcept
            : resource_(std::exchange(other.resource_, nullptr)),
              pointer_(std::exchange(other.pointer_, nullptr)) {}

        Lease& operator=(Lease&& other) noexcept {
            if (this != &other) {
                release();
                resource_ = std::exchange(other.resource_, nullptr);
                pointer_ = std::exchange(other.pointer_, nullptr);
            }
            return *this;
        }

        ~Lease() noexcept { release(); }

        explicit operator bool() const noexcept { return pointer_ != nullptr; }
        T* get() const noexcept { return pointer_; }
        T& operator*() const noexcept { return *pointer_; }
        T* operator->() const noexcept { return pointer_; }

        // No destruction of T, allocation, retry, wait or lock occurs here.
        void release() noexcept {
            SpscResource* resource = std::exchange(resource_, nullptr);
            pointer_ = nullptr;
            if (resource != nullptr)
                resource->readerActive_.store(false, std::memory_order_seq_cst);
        }

    private:
        friend class SpscResource;
        Lease(SpscResource* resource, T* pointer) noexcept
            : resource_(resource), pointer_(pointer) {}
        SpscResource* resource_ = nullptr;
        T* pointer_ = nullptr;
    };

    SpscResource() noexcept = default;
    SpscResource(const SpscResource&) = delete;
    SpscResource& operator=(const SpscResource&) = delete;
    SpscResource(SpscResource&&) = delete;
    SpscResource& operator=(SpscResource&&) = delete;

    // External precondition: worker and reader have stopped and all leases are
    // released. Any remaining object is deleted on the destructor's thread.
    ~SpscResource() = default;

    // Reader only. At most one weak CAS; overlap/reentrancy or a spurious
    // failure returns empty. There is no retry loop, including for targets
    // implementing weak CAS as a single load-exclusive/store-exclusive attempt.
    // The first load is only a hint. Re-load AFTER claiming the reader flag so
    // a withdrawn/reclaimed pointer from that first load is never dereferenced.
    Lease tryAcquire() noexcept {
        if (published_.load(std::memory_order_seq_cst) == nullptr)
            return {};
#if defined(DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT)
        DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT(0);
#endif
        bool expected = false;
        if (!readerActive_.compare_exchange_weak(
                expected, true, std::memory_order_seq_cst,
                std::memory_order_seq_cst))
            return {};
#if defined(DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT)
        DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT(1);
#endif
        T* pointer = published_.load(std::memory_order_seq_cst);
        if (pointer == nullptr) {
            readerActive_.store(false, std::memory_order_seq_cst);
            return {};
        }
        return Lease(this, pointer);
    }

    // Worker only. Allocate/initialize before this call. Failure leaves the
    // supplied unique_ptr untouched; an unreclaimed old object blocks publish.
    bool publish(std::unique_ptr<T>&& next) noexcept {
        if (owner_ != nullptr || !next)
            return false;
        owner_ = std::move(next);
        published_.store(owner_.get(), std::memory_order_seq_cst);
        return true;
    }

    // Worker only. Immediately prevents new leases from obtaining this object;
    // an already acquired lease remains valid. Returns prior publication state.
    bool withdraw() noexcept {
        return published_.exchange(nullptr, std::memory_order_seq_cst) != nullptr;
    }

    // Worker only. True means storage is empty after the call, including when
    // already empty. The consumer chooses polling cadence; this never waits.
    bool reclaim() noexcept {
        if (published_.load(std::memory_order_seq_cst) != nullptr ||
            readerActive_.load(std::memory_order_seq_cst))
            return false;
        owner_.reset();
        return true;
    }

    // Worker-only accessors. They do not authorize unsynchronized T access.
    T* workerOwned() noexcept { return owner_.get(); }
    const T* workerOwned() const noexcept { return owner_.get(); }
    bool hasStorage() const noexcept { return owner_ != nullptr; }

    // Either actor; status only. Use a Lease to access the object on the reader.
    bool published() const noexcept {
        return published_.load(std::memory_order_seq_cst) != nullptr;
    }

private:
    std::unique_ptr<T> owner_;
    std::atomic<T*> published_{nullptr};
    std::atomic<bool> readerActive_{false};
};

} // namespace dsp_lab::rt
