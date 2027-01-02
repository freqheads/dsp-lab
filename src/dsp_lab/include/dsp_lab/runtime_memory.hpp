// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <type_traits>

namespace dsp_lab::runtime {

enum class WriteJournalPolicy { ordered, latestPerAddress, indexedOrdered };

// Allocation-free staging and read-after-write forwarding for caller-owned RAM.
// This object never reads or writes the backing memory. Callers validate every
// address and finish all fallible work before publishing entries in order.
template<class Word, class Address, std::size_t Capacity,
         WriteJournalPolicy Policy = WriteJournalPolicy::ordered>
class FixedWriteJournal final {
    static_assert(Capacity > 0, "A write journal needs positive capacity");
    static_assert(std::is_integral_v<Word> && std::is_integral_v<Address>,
                  "Word and Address must be integral types");
    static_assert(Policy == WriteJournalPolicy::ordered ||
                  Policy == WriteJournalPolicy::latestPerAddress ||
                  Policy == WriteJournalPolicy::indexedOrdered, "Unknown journal policy");
    static_assert(Policy != WriteJournalPolicy::indexedOrdered ||
                  Capacity <= (std::numeric_limits<std::size_t>::max() - 1) / 2,
                  "Journal index capacity overflow");
public:
    struct Entry { Address address{}; Word value{}; };
    bool stage(Address address, Word value) noexcept {
        if constexpr (Policy == WriteJournalPolicy::latestPerAddress) {
            for (auto i = size_; i; --i) {
                if (entries_[i - 1].address == address) {
                    entries_[i - 1].value = value;
                    return true;
                }
            }
        }
        if (size_ == Capacity) return false;
        if constexpr (Policy == WriteJournalPolicy::indexedOrdered) {
            const auto bucket = findBucket(address);
            entries_[size_] = {address, value};
            index_[bucket] = ++size_;
        } else {
            entries_[size_++] = {address, value};
        }
        return true;
    }
    // Append a snapshot of another journal's ordered entries. A capacity
    // failure leaves this journal unchanged. Self-append duplicates the
    // original sequence exactly once; no backing memory is accessed.
    template<std::size_t SourceCapacity>
    bool append(const FixedWriteJournal<Word, Address, SourceCapacity>& source) noexcept {
        const auto count = source.size();
        if (count > Capacity - size_) return false;
        for (std::size_t i = 0; i < count; ++i) {
            const auto* entry = source.at(i);
            entries_[size_++] = {entry->address, entry->value};
        }
        return true;
    }
    std::optional<Word> latest(Address address) const noexcept {
        if constexpr (Policy == WriteJournalPolicy::indexedOrdered) {
            const auto offset = index_[findBucket(address)];
            return offset ? std::optional<Word>{entries_[offset - 1].value} : std::nullopt;
        }
        for (auto i = size_; i; --i)
            if (entries_[i - 1].address == address) return entries_[i - 1].value;
        return std::nullopt;
    }
    const Entry* at(std::size_t index) const noexcept {
        return index < size_ ? &entries_[index] : nullptr;
    }
    std::size_t size() const noexcept { return size_; }
    static constexpr std::size_t capacity() noexcept { return Capacity; }
    // Logical discard only. No backing-memory change and no implicit publish.
    void clear() noexcept {
        size_ = 0;
        if constexpr (Policy == WriteJournalPolicy::indexedOrdered) index_.fill(0);
    }
private:
    static constexpr std::size_t bucketCount =
        Policy == WriteJournalPolicy::indexedOrdered ? 2 * Capacity + 1 : 0;
    // Slots hold newest entry offset + 1. At most Capacity keys occupy more
    // than twice as many buckets, so every bounded probe finds an empty slot.
    std::size_t findBucket(Address address) const noexcept {
        if constexpr (Policy == WriteJournalPolicy::indexedOrdered) {
            auto bucket = std::size_t(std::uintmax_t(address) % bucketCount);
            for (std::size_t probes = 0; probes < bucketCount; ++probes) {
                const auto offset = index_[bucket];
                if (!offset || entries_[offset - 1].address == address) return bucket;
                if (++bucket == bucketCount) bucket = 0;
            }
        }
        return 0;
    }
    std::array<Entry, Capacity> entries_{};
    std::array<std::size_t, bucketCount> index_{};
    std::size_t size_ = 0;
};

// Same complete ordered event sequence and duplicate-capacity semantics as
// FixedWriteJournal, with a fixed open-addressed newest-entry lookup index.
template<class Word, class Address, std::size_t Capacity>
using IndexedWriteJournal = FixedWriteJournal<Word, Address, Capacity,
                                             WriteJournalPolicy::indexedOrdered>;

// Plain-RAM transaction image, not a write-event log. Distinct address keys
// must denote distinct physical cells. Intermediate overwrites are forwarded
// during processing and replaced in-place; iteration follows first insertion.
template<class Word, class Address, std::size_t Capacity>
using LatestWriteJournal = FixedWriteJournal<Word, Address, Capacity,
                                            WriteJournalPolicy::latestPerAddress>;

} // namespace dsp_lab::runtime
