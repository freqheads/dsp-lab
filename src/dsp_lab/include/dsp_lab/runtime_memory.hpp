// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <cstddef>
#include <optional>
#include <type_traits>

namespace dsp_lab::runtime {

// Allocation-free staging and read-after-write forwarding for caller-owned RAM.
// This object never reads or writes the backing memory. Callers validate every
// address and finish all fallible work before publishing entries in order.
template<class Word, class Address, std::size_t Capacity>
class FixedWriteJournal final {
    static_assert(Capacity > 0, "A write journal needs positive capacity");
    static_assert(std::is_integral_v<Word> && std::is_integral_v<Address>,
                  "Word and Address must be integral types");
public:
    struct Entry { Address address{}; Word value{}; };
    bool stage(Address address, Word value) noexcept {
        if (size_ == Capacity) return false;
        entries_[size_++] = {address, value};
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

} // namespace dsp_lab::runtime
