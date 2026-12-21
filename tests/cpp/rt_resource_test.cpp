namespace rt_resource_test { void point(unsigned) noexcept; }
#define DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT(stage) ::rt_resource_test::point(stage)
#include <dsp_lab/rt_resource.hpp>
#undef DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT

#include <atomic>
#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <new>
#include <thread>
#include <type_traits>
#include <utility>

// Test setup and contract checks must also execute in Release/NDEBUG builds.
#define CHECK(expression) do { \
    if (!(expression)) { \
        std::fprintf(stderr, "rt_resource_test:%d: %s\n", __LINE__, #expression); \
        std::abort(); \
    } \
} while (false)

namespace {
thread_local bool audioThread = false;
std::atomic<unsigned> audioAllocations{0}, audioDeletions{0};
std::atomic<unsigned> created{0}, destroyed{0}, failures{0};
thread_local bool hooksEnabled = false;
std::atomic<unsigned> pauseAt{~0u}, entered{0};
std::atomic<bool> proceed{false};
void allocated() noexcept {
    if (audioThread) audioAllocations.fetch_add(1, std::memory_order_relaxed);
}
void deleted() noexcept {
    if (audioThread) audioDeletions.fetch_add(1, std::memory_order_relaxed);
}
struct Item {
    explicit Item(unsigned generation) noexcept
        : value(generation), complement(~generation) {
        created.fetch_add(1, std::memory_order_relaxed);
    }
    ~Item() {
        if (audioThread) failures.fetch_add(1, std::memory_order_relaxed);
        destroyed.fetch_add(1, std::memory_order_relaxed);
    }
    const unsigned value;
    const unsigned complement;
};
using Resource = dsp_lab::rt::SpscResource<Item>;
Resource::Lease acquireForTest(Resource& resource) {
    // Test scheduler only: simulate successive optional callbacks until the
    // weak CAS succeeds. The production helper itself never retries.
    for (unsigned i = 0; i < 10000; ++i) {
        auto lease = resource.tryAcquire();
        if (lease) return lease;
        std::this_thread::yield();
    }
    std::abort();
}
void verify(Item* item) noexcept {
    if (item == nullptr || item->complement != ~item->value || item->value == 0)
        failures.fetch_add(1, std::memory_order_relaxed);
}

void basicOwnership() {
    Resource resource;
    CHECK(!resource.hasStorage() && !resource.published());
    CHECK(resource.workerOwned() == nullptr && !resource.tryAcquire());
    CHECK(resource.reclaim() && !resource.withdraw());
    std::unique_ptr<Item> empty;
    CHECK(!resource.publish(std::move(empty)) && !empty);
    auto first = std::make_unique<Item>(1);
    Item* pointer = first.get();
    CHECK(resource.publish(std::move(first)) && !first);
    CHECK(resource.hasStorage() && resource.published());
    CHECK(resource.workerOwned() == pointer);
    const Resource& constResource = resource;
    CHECK(constResource.workerOwned() == pointer);
    CHECK(!resource.reclaim());
    auto rejected = std::make_unique<Item>(2);
    Item* rejectedPointer = rejected.get();
    CHECK(!resource.publish(std::move(rejected)));
    CHECK(rejected.get() == rejectedPointer);

    auto lease = acquireForTest(resource);
    CHECK(lease.get() == pointer);
    verify(lease.get());
    verify(&*lease);
    CHECK(lease->value == 1);
    CHECK(!resource.tryAcquire()); // Must not clear the held lease's flag.
    CHECK(resource.withdraw() && !resource.published());
    CHECK(!resource.withdraw() && !resource.tryAcquire());
    CHECK(!resource.reclaim());
    const auto before = destroyed.load();
    auto moved = std::move(lease);
    CHECK(!lease && moved.get() == pointer);
    Resource::Lease assigned;
    assigned = std::move(moved);
    CHECK(!moved && assigned.get() == pointer);
    lease.release();
    moved.release();
    CHECK(!resource.reclaim()); // Releasing moved-from leases is inert.
    assigned.release();
    assigned.release(); // Explicit release is idempotent.
    CHECK(destroyed.load() == before); // Reader release never destroys T.
    CHECK(resource.reclaim() && !resource.hasStorage());
    CHECK(destroyed.load() == before + 1);
    CHECK(resource.publish(std::move(rejected)) && !rejected);
    CHECK(resource.withdraw() && resource.reclaim());

    // Move assignment can release a lease from another resource exactly once.
    Resource a, b;
    CHECK(a.publish(std::make_unique<Item>(3)));
    CHECK(b.publish(std::make_unique<Item>(4)));
    auto aLease = acquireForTest(a);
    auto bLease = acquireForTest(b);
    a.withdraw(); b.withdraw();
    aLease = std::move(bLease);
    CHECK(a.reclaim() && !b.reclaim() && !bLease);
    aLease.release();
    CHECK(b.reclaim());
}

void forcedHeldLease() {
    Resource resource;
    CHECK(resource.publish(std::make_unique<Item>(5)));
    std::atomic<unsigned> stage{0};
    std::thread audio([&] {
        audioThread = true;
        auto lease = acquireForTest(resource);
        stage.store(1);
        while (stage.load() != 2) std::this_thread::yield();
        verify(lease.get());
        lease.release();
        stage.store(3);
        audioThread = false;
    });
    while (stage.load() != 1) std::this_thread::yield();
    const auto before = destroyed.load();
    CHECK(resource.withdraw());
    for (unsigned i = 0; i < 1000; ++i) CHECK(!resource.reclaim());
    CHECK(destroyed.load() == before && resource.hasStorage());
    auto next = std::make_unique<Item>(6);
    Item* pointer = next.get();
    CHECK(!resource.publish(std::move(next)) && next.get() == pointer);
    stage.store(2);
    while (stage.load() != 3) std::this_thread::yield();
    audio.join();
    CHECK(resource.reclaim());
    CHECK(destroyed.load() == before + 1);
    CHECK(resource.publish(std::move(next)));
    auto lease = acquireForTest(resource);
    CHECK(lease.get() == pointer && lease->value == 6);
    lease.release();
    CHECK(resource.withdraw() && resource.reclaim());
}

// Deterministic test allocator reuses the exact address after worker retirement.
// Its backing slot is test-owned static storage; no production allocator changes.
struct ReusedItem {
    explicit ReusedItem(unsigned v) noexcept : value(v) { created.fetch_add(1); }
    ~ReusedItem() { destroyed.fetch_add(1); }
    static void* operator new(std::size_t);
    static void operator delete(void*) noexcept;
    unsigned value;
};
alignas(std::max_align_t) unsigned char reusedSlot[sizeof(ReusedItem)];
bool reusedSlotOccupied = false; // Worker-only.
void* ReusedItem::operator new(std::size_t size) {
    allocated();
    CHECK(size == sizeof(ReusedItem) && !reusedSlotOccupied);
    reusedSlotOccupied = true;
    return reusedSlot;
}
void ReusedItem::operator delete(void* pointer) noexcept {
    deleted();
    CHECK(pointer == reusedSlot && reusedSlotOccupied);
    reusedSlotOccupied = false;
}

void forcedActualAcquireBoundaries() {
    using ReusedResource = dsp_lab::rt::SpscResource<ReusedItem>;
    unsigned successfulReplacements = 0;
    for (unsigned scenario = 0; scenario < 3; ++scenario) {
        ReusedResource resource;
        auto first = std::make_unique<ReusedItem>(1);
        ReusedItem* const originalAddress = first.get();
        CHECK(resource.publish(std::move(first)));
        pauseAt.store(scenario == 2 ? 1 : 0);
        entered.store(0); proceed.store(false);
        std::atomic<unsigned> observed{~0u};
        std::thread audio([&] {
            audioThread = true;
            hooksEnabled = true;
            auto lease = resource.tryAcquire();
            // With scenario2's pause AFTER successful CAS, a spurious failure
            // before the pause is retried only by this test scheduler.
            while (scenario == 2 && entered.load() == 0) {
                lease = resource.tryAcquire();
            }
            hooksEnabled = false;
            observed.store(lease ? lease->value : 0);
            lease.release();
            audioThread = false;
        });
        while (entered.load() == 0) std::this_thread::yield();
        CHECK(resource.withdraw());
        if (scenario == 2) {
            // Successful CAS pins ownership even before the pointer reload.
            CHECK(!resource.reclaim());
        } else {
            // Reader is paused INSIDE tryAcquire after stale publication hint.
            CHECK(resource.reclaim());
            if (scenario == 1) {
                auto replacement = std::make_unique<ReusedItem>(2);
                CHECK(replacement.get() == originalAddress);
                CHECK(resource.publish(std::move(replacement)));
            }
        }
        proceed.store(true);
        audio.join();
        if (scenario == 1) {
            CHECK(observed.load() == 0 || observed.load() == 2);
            successfulReplacements += observed.load() == 2 ? 1u : 0u;
        } else {
            CHECK(observed.load() == 0);
        }
        resource.withdraw();
        CHECK(resource.reclaim() && !reusedSlotOccupied);
    }
    // On the validation targets the replacement scenario must actually reach
    // the post-CAS reload, not pass solely through a spurious-CAS empty lease.
    CHECK(successfulReplacements == 1);
    pauseAt.store(~0u);
}

// Enumerate every sequentially-consistent ordering of the protocol's atomic
// boundaries, including stale precheck -> withdraw -> reclaim -> claim/reload,
// and replacement publication. This has no production test hooks. The unsafe
// alternative deliberately borrowing the precheck must produce a counterexample.
struct Model {
    unsigned audio = 0, worker = 0;
    unsigned published = 1, owned = 1, hint = 0, borrowed = 0;
    unsigned deletedMask = 0;
    bool active = false, mayReclaim = false, publicationWasNull = false;
};
unsigned modelLeaves = 0;
bool enumerate(Model model, bool unsafeHint) {
    if (model.audio == 5 && model.worker == 6) {
        ++modelLeaves;
        return false;
    }
    bool unsafe = false;
    if (model.audio != 5) {
        Model next = model;
        switch (next.audio++) {
        case 0:
            next.hint = next.published;
            if (next.hint == 0) next.audio = 5;
            break;
        case 1:
            if (next.active) next.audio = 5;
            else next.active = true;
            break;
        case 2:
            next.borrowed = unsafeHint ? next.hint : next.published;
            if (next.borrowed == 0) next.audio = 4;
            break;
        case 3:
            if (next.borrowed != next.owned ||
                (next.deletedMask & (1u << next.borrowed)) != 0)
                unsafe = true;
            break;
        case 4: next.active = false; break;
        }
        unsafe = enumerate(next, unsafeHint) || unsafe;
    }
    if (model.worker != 6) {
        Model next = model;
        switch (next.worker++) {
        case 0: next.published = 0; break;
        case 1: next.publicationWasNull = next.published == 0; break;
        case 2: next.mayReclaim = next.publicationWasNull && !next.active; break;
        case 3:
            if (next.mayReclaim) {
                next.deletedMask |= 1u << next.owned;
                next.owned = 0;
            }
            break;
        case 4: if (next.owned == 0) next.owned = 2; break;
        case 5: if (next.owned == 2) next.published = 2; break;
        }
        unsafe = enumerate(next, unsafeHint) || unsafe;
    }
    return unsafe;
}

void concurrentStress() {
    Resource resource;
    std::atomic<bool> finished{false};
    std::atomic<unsigned> reads{0};
    std::thread audio([&] {
        audioThread = true;
        while (!finished.load()) {
            auto lease = resource.tryAcquire();
            if (lease) {
                verify(lease.get());
                if (resource.tryAcquire()) failures.fetch_add(1);
                verify(lease.get());
                reads.fetch_add(1);
            }
        }
        audioThread = false;
    });
    for (unsigned generation = 1; generation <= 20000; ++generation) {
        CHECK(resource.publish(std::make_unique<Item>(generation)));
        if (generation % 2 == 0) std::this_thread::yield();
        resource.withdraw();
        while (!resource.reclaim()) std::this_thread::yield();
    }
    finished.store(true);
    audio.join();
    CHECK(resource.reclaim() && !resource.hasStorage());
    CHECK(reads.load() != 0);
}
} // namespace

void rt_resource_test::point(unsigned stage) noexcept {
    if (hooksEnabled && pauseAt.load() == stage) {
        entered.store(stage + 1);
        while (!proceed.load()) std::this_thread::yield();
    }
}

// Keep the replacement allocation hooks visible at call boundaries. Inlining
// their malloc/free bodies makes GCC diagnose a spurious new/delete mismatch
// and can also invalidate allocation instrumentation under optimization.
#if defined(__GNUC__) || defined(__clang__)
#define DSP_LAB_RT_TEST_NOINLINE __attribute__((noinline))
#else
#define DSP_LAB_RT_TEST_NOINLINE
#endif
DSP_LAB_RT_TEST_NOINLINE void* operator new(std::size_t size) {
    allocated();
    if (void* p = std::malloc(size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
DSP_LAB_RT_TEST_NOINLINE void* operator new[](std::size_t size) { return ::operator new(size); }
DSP_LAB_RT_TEST_NOINLINE void operator delete(void* p) noexcept { deleted(); std::free(p); }
DSP_LAB_RT_TEST_NOINLINE void operator delete[](void* p) noexcept { ::operator delete(p); }
DSP_LAB_RT_TEST_NOINLINE void operator delete(void* p, std::size_t) noexcept { ::operator delete(p); }
DSP_LAB_RT_TEST_NOINLINE void operator delete[](void* p, std::size_t) noexcept { ::operator delete(p); }

int main() {
    static_assert(!std::is_copy_constructible_v<Resource>);
    static_assert(!std::is_move_constructible_v<Resource>);
    static_assert(!std::is_copy_constructible_v<Resource::Lease>);
    static_assert(std::is_nothrow_move_constructible_v<Resource::Lease>);
    static_assert(std::is_nothrow_move_assignable_v<Resource::Lease>);
    static_assert(std::is_nothrow_destructible_v<Resource::Lease>);
    basicOwnership();
    forcedHeldLease();
    forcedActualAcquireBoundaries();
    CHECK(!enumerate({}, false));
    const unsigned safeLeaves = modelLeaves;
    CHECK(enumerate({}, true));
    concurrentStress();
    CHECK(failures.load() == 0);
    CHECK(created.load() == destroyed.load());
    CHECK(audioAllocations.load() == 0 && audioDeletions.load() == 0);
    std::cout << "rt resource contracts passed; SC schedules " << safeLeaves
              << "; created/deleted " << created.load()
              << "; audio allocations/deletions 0/0\n";
}
