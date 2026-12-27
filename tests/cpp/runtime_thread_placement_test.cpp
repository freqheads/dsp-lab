#include <dsp_lab/runtime_thread_placement.hpp>

#include <atomic>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {

using dsp_lab::rt::captureThreadCpuMask;
using dsp_lab::rt::discoverDedicatedCpus;
using dsp_lab::rt::discoverPerformanceCpuPool;
using dsp_lab::rt::ScopedThreadCpuAffinity;
using dsp_lab::rt::thread_placement_detail::CpuInfo;
using dsp_lab::rt::thread_placement_detail::cortexA55;
using dsp_lab::rt::thread_placement_detail::cortexA76;
using dsp_lab::rt::thread_placement_detail::midrModel;
using dsp_lab::rt::thread_placement_detail::selectCpus;
using dsp_lab::rt::thread_placement_detail::selectPerformancePool;

void require(bool condition, const char* context) {
    if (!condition) {
        std::cerr << context << '\n';
        std::abort();
    }
}

void testTopologyPolicy() {
    static_assert(midrModel(0x413fd052u) == cortexA55, "ignore MIDR variant and revision");
    static_assert(midrModel(0x412fd0b3u) == cortexA76, "ignore MIDR variant and revision");
    const CpuInfo little[] = {{1, 0, cortexA55}, {3, 0, cortexA55}, {5, 0, cortexA55}};
    const auto a55 = selectCpus<4>(little, 3, 2);
    require(a55.count() == 2 && a55.cpu(0) == 1 && a55.cpu(1) == 3,
            "restricted A55-only mask picks distinct eligible CPUs");
    const auto littlePool = selectPerformancePool<4>(little, 3);
    require(littlePool.count() == 3 && littlePool.cpu(2) == 5,
            "performance pool includes the complete eligible homogeneous group");
    require(a55.cpu(2) == -1, "an index outside the plan is unavailable");

    CpuInfo mixed[] = {{0, 320, cortexA55}, {2, 1024, cortexA76}, {6, 320, cortexA55},
                       {7, 1024, cortexA76}};
    const auto a76 = selectCpus<2>(mixed, 4, 2);
    require(a76.count() == 2 && a76.cpu(0) == 2 && a76.cpu(1) == 7,
            "heterogeneous topology selects the full fast subset");
    const auto fastPool = selectPerformancePool<4>(mixed, 4);
    require(fastPool.count() == 2 && fastPool.cpu(0) == 2 && fastPool.cpu(1) == 7,
            "pool retains every preferred CPU without filling from the slower group");
    require(selectPerformancePool<2>(mixed, 4).count() == 0,
            "bounded pool cannot silently truncate a larger topology");
    require(selectCpus<4>(mixed, 4, 3).count() == 0,
            "cannot fill a partial fast subset with slower CPUs");

    for (auto& item : mixed) item.capacity = 1024;
    const auto fallback = selectCpus<2>(mixed, 4, 2);
    require(fallback.count() == 2 && fallback.cpu(0) == 2 && fallback.cpu(1) == 7,
            "equal capacity uses the known model ordering");
    require(selectPerformancePool<4>(mixed, 4).count() == 2,
            "complete pool shares the known-model fallback policy");
    mixed[1].capacity = 0;
    require(selectCpus<2>(mixed, 4, 2).cpu(0) == 2, "missing capacity also uses model ordering");

    const CpuInfo partlyKnown[] = {{2, 300, 0}, {5, 1024, 0}, {7, 1024, 0}};
    require(selectCpus<2>(partlyKnown, 3, 2).cpu(0) == 5,
            "distinct complete kernel capacities work without model IDs");
    const CpuInfo tied[] = {{0, 300, cortexA55}, {2, 1024, cortexA55}, {7, 1024, cortexA76}};
    require(selectCpus<2>(tied, 3, 1).count() == 0,
            "different known CPU models with equal top capacity are ambiguous");
    require(selectPerformancePool<4>(tied, 3).count() == 0,
            "pool rejects an ambiguous preferred group");
    const CpuInfo unknown[] = {{2, 1024, 0}, {4, 1024, 0}};
    require(selectCpus<2>(unknown, 2, 1).count() == 0,
            "uniform capacity with unknown topology is ambiguous");
    require(selectPerformancePool<4>(unknown, 2).count() == 0,
            "pool cannot guess a preferred group on an unknown uniform topology");
    require(selectCpus<4>(mixed, 4, 0).count() == 0, "reject request for zero CPUs");
    require(selectCpus<2>(mixed, 4, 3).count() == 0, "reject request larger than plan");
    require(selectCpus<4>(nullptr, 0, 3).count() == 0, "empty topology returns an empty plan");
    require(selectPerformancePool<4>(nullptr, 0).count() == 0 &&
            selectPerformancePool<4>(nullptr, 3).count() == 0, "pool rejects absent topology storage");
}

#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
cpu_set_t readMask(pthread_t thread) {
    cpu_set_t mask;
    CPU_ZERO(&mask);
    require(::pthread_getaffinity_np(thread, sizeof(mask), &mask) == 0, "get live affinity");
    return mask;
}

void testLinuxAffinity() {
    if (!captureThreadCpuMask().count()) {
        std::cout << "GNU Linux ARM64 affinity unavailable\n";
        return;
    }
    const auto parent = ::pthread_self();
    const auto parentMask = readMask(parent);
    // Passing a captured mask must never move the caller, even if discovery
    // cannot identify a valid group on this machine.
    (void)discoverDedicatedCpus<4>(1, captureThreadCpuMask());
    const auto discoveredPool = discoverPerformanceCpuPool(captureThreadCpuMask());
    for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu)
        require(!discoveredPool.contains(cpu) || CPU_ISSET(cpu, &parentMask),
                "discovered pool is a subset of the caller's eligible mask");
    const auto afterDiscover = readMask(parent);
    require(CPU_EQUAL(&parentMask, &afterDiscover), "discovery is read-only");

    std::atomic<bool> done{false};
    std::thread worker([&] {
        while (!done.load(std::memory_order_acquire)) std::this_thread::yield();
        const auto self = ::pthread_self();
        const auto before = readMask(self);
        const auto ownPool = captureThreadCpuMask();
        for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
            if (!CPU_ISSET(cpu, &before)) continue;
            {
                ScopedThreadCpuAffinity lease;
                if (!lease.pin(cpu)) break;
                const auto current = readMask(self);
                require(CPU_COUNT(&current) == 1 && CPU_ISSET(cpu, &current),
                        "implicit pin targets the calling thread");
                require(lease.restrictTo(ownPool), "implicit pool overload follows the same worker target");
                const auto pooled = readMask(self);
                require(CPU_EQUAL(&pooled, &before), "implicit pool readback includes all original eligible CPUs");
            }
            const auto after = readMask(self);
            require(CPU_EQUAL(&before, &after), "destruction restores the calling thread");
            break;
        }
    });
    const auto target = worker.native_handle();
    const auto inherited = readMask(target);
    int first = -1;
    int second = -1;
    int unavailable = -1;
    for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
        if (CPU_ISSET(cpu, &inherited)) {
            if (first < 0) first = cpu;
            else if (second < 0) second = cpu;
        } else if (unavailable < 0) {
            unavailable = cpu;
        }
    }
    require(first >= 0, "worker inherited at least one CPU");

    bool applied;
    {
        ScopedThreadCpuAffinity lease;
        require(!lease.pin(-1, target) && !lease.pin(CPU_SETSIZE, target),
                "reject invalid logical CPU numbers");
        if (unavailable >= 0)
            require(!lease.pin(unavailable, target), "reject CPUs outside the inherited mask");
        applied = lease.pin(first, target);
        if (applied) {
            const auto pinnedMask = readMask(target);
            require(CPU_COUNT(&pinnedMask) == 1 && CPU_ISSET(first, &pinnedMask),
                    "explicit target has an effective singleton mask");
            const auto sharedMask = captureThreadCpuMask().intersected(captureThreadCpuMask(target));
            require(sharedMask.count() == 1 && sharedMask.contains(first),
                    "intersection drops CPUs only available to the coordinator");
            require(!lease.pin(first), "a lease cannot retarget from worker to coordinator");
            if (second >= 0)
                require(lease.pin(second, target), "existing lease can repin inside its initial mask");
            require(lease.restore() && lease.restore(), "explicit restore is idempotent");
            const auto restoredMask = readMask(target);
            require(CPU_EQUAL(&restoredMask, &inherited), "explicit restore recovers inherited mask");
            require(lease.pin(first, target), "a restored lease can pin again");
        }
    }
    const auto finalTargetMask = readMask(target);
    const auto finalParentMask = readMask(parent);
    require(CPU_EQUAL(&finalTargetMask, &inherited), "destruction leaves the target's original mask");
    require(CPU_EQUAL(&finalParentMask, &parentMask), "remote lease leaves the coordinator unchanged");
    if (second >= 0) {
        // The worker is still idle. Capture a two-CPU pool without modifying
        // the coordinator, then restore before beginning the placement lease.
        cpu_set_t pair;
        CPU_ZERO(&pair); CPU_SET(first, &pair); CPU_SET(second, &pair);
        if (::pthread_setaffinity_np(target, sizeof(pair), &pair) == 0) {
            const auto pool = captureThreadCpuMask(target);
            require(::pthread_setaffinity_np(target, sizeof(inherited), &inherited) == 0,
                    "restore test setup before pool lease");
            {
                ScopedThreadCpuAffinity lease;
                require(!lease.restrictTo(dsp_lab::rt::ThreadCpuMask{}, target), "empty pool does not change target");
                require(lease.restrictTo(pool, target), "explicit live worker accepts a multi-CPU pool");
                const auto current = readMask(target);
                require(CPU_EQUAL(&current, &pair) && CPU_COUNT(&current) == 2,
                        "pool readback retains multiple logical CPUs for OS scheduling");
                require(!lease.restrictTo(pool), "pool lease cannot retarget to coordinator");
                require(lease.pin(first, target) && lease.restrictTo(pool, target),
                        "same lease can move between singleton and pool within its original mask");
                require(lease.restore() && lease.restore(), "pool restore is explicit and idempotent");
                require(lease.restrictTo(pool, target), "restored lease can apply a pool again");
            }
            const auto restored = readMask(target);
            require(CPU_EQUAL(&restored, &inherited), "pool destruction restores the original worker mask");

            // A separate lease begins with a one-CPU inherited mask. Foreign
            // pool members can never expand it; a disjoint pool fails closed.
            cpu_set_t foreign;
            CPU_ZERO(&foreign); CPU_SET(second, &foreign);
            require(::pthread_setaffinity_np(target, sizeof(foreign), &foreign) == 0,
                    "prepare disjoint test pool while worker is idle");
            const auto disjoint = captureThreadCpuMask(target);
            cpu_set_t narrow;
            CPU_ZERO(&narrow); CPU_SET(first, &narrow);
            require(::pthread_setaffinity_np(target, sizeof(narrow), &narrow) == 0,
                    "prepare restricted inherited worker mask");
            {
                ScopedThreadCpuAffinity lease;
                require(!lease.restrictTo(disjoint, target), "outside-only pool is rejected");
                require(lease.restrictTo(pool, target), "mixed pool intersects inherited eligibility");
                const auto intersection = readMask(target);
                require(CPU_EQUAL(&intersection, &narrow), "effective pool never expands inherited worker mask");
                require(lease.restore(), "restore restricted inherited mask before worker exit");
            }
            require(::pthread_setaffinity_np(target, sizeof(inherited), &inherited) == 0,
                    "restore controlled test setup");
        }
    }
    const auto afterPools = readMask(parent);
    require(CPU_EQUAL(&afterPools, &parentMask), "all pool operations leave coordinator affinity unchanged");
    done.store(true, std::memory_order_release);
    worker.join();
    std::cout << (applied ? "GNU Linux ARM64 affinity pin/restore passed\n"
                          : "GNU Linux ARM64 affinity pin denied by host\n");
}
#else
void testPortableFallback() {
    const auto current = captureThreadCpuMask();
    require(current.count() == 0 && !current.contains(0), "fallback capture has no CPUs");
    require(current.intersected(current).count() == 0, "fallback intersection has no CPUs");
    const auto plan = discoverDedicatedCpus<4>(1);
    require(plan.count() == 0 && plan.cpu(0) == -1, "fallback discovery has no plan");
    require(discoverDedicatedCpus<4>(1, current).count() == 0, "fallback honors explicit mask API");
    require(discoverPerformanceCpuPool(current).count() == 0 && discoverPerformanceCpuPool().count() == 0,
            "fallback pool discovery has no eligible CPUs");
    ScopedThreadCpuAffinity lease;
    require(!lease.pin(0) && lease.restore(), "fallback has no affinity to restore");
    require(!lease.restrictTo(current) && lease.restore(), "fallback pool cannot alter affinity");
}
#endif

} // namespace

int main() {
    testTopologyPolicy();
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    testLinuxAffinity();
#else
    testPortableFallback();
#endif
    std::cout << "thread placement contracts passed\n";
}
