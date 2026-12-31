// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <type_traits>

namespace dsp_lab::runtime {

enum class WriteJournalPolicy { ordered, latestPerAddress };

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
                  Policy == WriteJournalPolicy::latestPerAddress, "Unknown journal policy");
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
        entries_[size_++] = {address, value};
        return true;
    }
    std::optional<Word> latest(Address address) const noexcept {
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
    void clear() noexcept { size_ = 0; }
private:
    std::array<Entry, Capacity> entries_{};
    std::size_t size_ = 0;
};

// Plain-RAM transaction image, not a write-event log. Distinct address keys
// must denote distinct physical cells. Intermediate overwrites are forwarded
// during processing and replaced in-place; iteration follows first insertion.
template<class Word, class Address, std::size_t Capacity>
using LatestWriteJournal = FixedWriteJournal<Word, Address, Capacity,
                                            WriteJournalPolicy::latestPerAddress>;

} // namespace dsp_lab::runtime
