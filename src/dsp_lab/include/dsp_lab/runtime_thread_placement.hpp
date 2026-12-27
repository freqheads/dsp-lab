// SPDX-License-Identifier: MIT
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
#include <cstdio>
#include <limits>
#include <pthread.h>
#include <sched.h>
#endif

namespace dsp_lab::rt {

template<std::size_t MaxWorkers>
class DedicatedCpuPlan {
public:
    constexpr DedicatedCpuPlan() noexcept = default;

    constexpr DedicatedCpuPlan(std::array<int, MaxWorkers> cpus, std::size_t count) noexcept
        : cpus_(cpus), count_(count <= MaxWorkers ? count : 0) {}

    constexpr std::size_t count() const noexcept { return count_; }
    constexpr int cpu(std::size_t index) const noexcept {
        return index < count_ ? cpus_[index] : -1;
    }

private:
    std::array<int, MaxWorkers> cpus_{};
    std::size_t count_ = 0;
};

namespace thread_placement_detail {

struct CpuInfo {
    int id;
    unsigned capacity;
    std::uint32_t model;
};

// MIDR implementer and part number; exclude dynamic revision/variant fields.
constexpr std::uint32_t midrModel(std::uint64_t midr) noexcept {
    return static_cast<std::uint32_t>(midr & 0xff00fff0u);
}
inline constexpr auto cortexA55 = midrModel(0x410fd050);
inline constexpr auto cortexA76 = midrModel(0x410fd0b0);

// The caller enumerates the eligible logical CPUs once, in increasing order.
// Use scheduler capacity first and require a complete top performance group.
template<std::size_t MaxWorkers>
DedicatedCpuPlan<MaxWorkers> selectCpus(const CpuInfo* cpus, std::size_t count,
                                      std::size_t requested) noexcept {
    if (!requested || requested > MaxWorkers || requested > count) return {};

    bool allCapacities = true;
    bool capacityVaries = false;
    bool sameKnownModel = cpus[0].model != 0;
    bool knownPair = true;
    unsigned highestCapacity = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& info = cpus[i];
        allCapacities &= info.capacity != 0;
        capacityVaries |= info.capacity != cpus[0].capacity;
        sameKnownModel &= info.model == cpus[0].model;
        knownPair &= info.model == cortexA55 || info.model == cortexA76;
        if (info.capacity > highestCapacity) highestCapacity = info.capacity;
    }

    // CPU speeds in different microarchitectures are not directly comparable
    // by frequency. If capacity is inconclusive, use the known ARM model pair.
    const bool useCapacity = allCapacities && (capacityVaries || sameKnownModel);
    if (!useCapacity && !sameKnownModel && !knownPair) return {};
    std::uint32_t preferredModel = cpus[0].model;
    if (!useCapacity && knownPair) {
        for (std::size_t i = 0; i < count; ++i)
            if (cpus[i].model == cortexA76) preferredModel = cortexA76;
    }

    std::array<int, MaxWorkers> selected{};
    std::size_t selectedCount = 0;
    std::uint32_t identifiedModel = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& info = cpus[i];
        if (useCapacity ? info.capacity != highestCapacity : info.model != preferredModel) continue;
        if (info.model) {
            // A tie between different known models leaves the best group ambiguous.
            if (identifiedModel && identifiedModel != info.model) return {};
            identifiedModel = info.model;
        }
        if (selectedCount < requested) selected[selectedCount++] = info.id;
    }
    if (selectedCount != requested) return {};
    return {selected, selectedCount};
}

#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
inline unsigned long long readSysfsCpuValue(int cpu, const char* field, bool hex = false) noexcept {
    char path[112];
    const auto length = std::snprintf(path, sizeof(path), "/sys/devices/system/cpu/cpu%d/%s", cpu, field);
    if (length < 0 || static_cast<std::size_t>(length) >= sizeof(path)) return 0;
    std::FILE* stream = std::fopen(path, "r");
    if (!stream) return 0;
    unsigned long long value = 0;
    const auto fields = hex ? std::fscanf(stream, "%llx", &value) : std::fscanf(stream, "%llu", &value);
    std::fclose(stream);
    return fields == 1 ? value : 0;
}
#endif

} // namespace thread_placement_detail

// An empty mask denotes an unavailable capture or an empty intersection.
class ThreadCpuMask {
public:
    std::size_t count() const noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        return static_cast<std::size_t>(CPU_COUNT(&mask_));
#else
        return 0;
#endif
    }

    bool contains(int cpu) const noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        return cpu >= 0 && cpu < CPU_SETSIZE && CPU_ISSET(cpu, &mask_);
#else
        (void)cpu;
        return false;
#endif
    }

    ThreadCpuMask intersected(const ThreadCpuMask& other) const noexcept {
        ThreadCpuMask intersection;
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        CPU_AND(&intersection.mask_, &mask_, &other.mask_);
#else
        (void)other;
#endif
        return intersection;
    }

private:
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    cpu_set_t mask_{};
    friend ThreadCpuMask captureThreadCpuMask(pthread_t thread) noexcept;
#endif
};

#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
// The caller ensures the target remains live until this call returns.
inline ThreadCpuMask captureThreadCpuMask(pthread_t thread) noexcept {
    ThreadCpuMask snapshot;
    if (::pthread_getaffinity_np(thread, sizeof(snapshot.mask_), &snapshot.mask_) != 0)
        CPU_ZERO(&snapshot.mask_);
    return snapshot;
}
#endif

inline ThreadCpuMask captureThreadCpuMask() noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    return captureThreadCpuMask(::pthread_self());
#else
    return {};
#endif
}

// Setup only. Observes CPU topology directly without changing any CPU mask.
template<std::size_t MaxWorkers>
DedicatedCpuPlan<MaxWorkers> discoverDedicatedCpus(std::size_t requested,
                                                   const ThreadCpuMask& allowed) noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    if (!requested || requested > MaxWorkers || allowed.count() < requested) return {};

    std::array<thread_placement_detail::CpuInfo, CPU_SETSIZE> eligible;
    std::size_t count = 0;
    for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
        if (!allowed.contains(cpu)) continue;
        const auto capacity = thread_placement_detail::readSysfsCpuValue(cpu, "cpu_capacity");
        const auto midr = thread_placement_detail::readSysfsCpuValue(cpu, "regs/identification/midr_el1", true);
        const auto boundedCapacity = capacity <= std::numeric_limits<unsigned>::max() ?
            static_cast<unsigned>(capacity) : 0u;
        eligible[count++] = {cpu, boundedCapacity, thread_placement_detail::midrModel(midr)};
    }
    return thread_placement_detail::selectCpus<MaxWorkers>(eligible.data(), count, requested);
#else
    (void)requested;
    (void)allowed;
    return {};
#endif
}

template<std::size_t MaxWorkers>
DedicatedCpuPlan<MaxWorkers> discoverDedicatedCpus(std::size_t requested) noexcept {
    return discoverDedicatedCpus<MaxWorkers>(requested, captureThreadCpuMask());
}

// A setup-time lease for one live thread. Give the lease single-owner access
// and restore or destroy it before the target exits. Never modify the same
// target from multiple leases or other affinity policies concurrently.
class ScopedThreadCpuAffinity {
public:
    ScopedThreadCpuAffinity() noexcept = default;
    ~ScopedThreadCpuAffinity() { restore(); }
    ScopedThreadCpuAffinity(const ScopedThreadCpuAffinity&) = delete;
    ScopedThreadCpuAffinity& operator=(const ScopedThreadCpuAffinity&) = delete;

    bool pin(int cpu) noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        return pin(cpu, ::pthread_self());
#else
        (void)cpu;
        return false;
#endif
    }

#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    bool pin(int cpu, pthread_t thread) noexcept {
        if (cpu < 0 || cpu >= CPU_SETSIZE || (changed_ && !::pthread_equal(thread_, thread)))
            return false;
        if (!changed_ && ::pthread_getaffinity_np(thread, sizeof(inherited_), &inherited_) != 0)
            return false;
        if (!CPU_ISSET(cpu, &inherited_)) return false;

        cpu_set_t selected;
        CPU_ZERO(&selected);
        CPU_SET(cpu, &selected);
        if (::pthread_setaffinity_np(thread, sizeof(selected), &selected) != 0) return false;
        thread_ = thread;
        changed_ = true;
        if (matches(selected)) return true;
        restore();
        return false;
    }
#endif

    // Return true if no placement remains to restore, or if readback matches
    // the original mask. A narrowed mask after a cpuset change reports false.
    bool restore() noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        if (!changed_) return true;
        if (::pthread_setaffinity_np(thread_, sizeof(inherited_), &inherited_) != 0 ||
            !matches(inherited_))
            return false;
        changed_ = false;
#endif
        return true;
    }

private:
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    bool matches(const cpu_set_t& expected) const noexcept {
        cpu_set_t result;
        CPU_ZERO(&result);
        return ::pthread_getaffinity_np(thread_, sizeof(result), &result) == 0 &&
            CPU_EQUAL(&result, &expected);
    }

    pthread_t thread_{};
    cpu_set_t inherited_{};
    bool changed_ = false;
#endif
};

} // namespace dsp_lab::rt
