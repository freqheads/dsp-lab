#include <dsp_lab/rt_spsc_queue.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {

void require(bool condition, const char* context) {
    if (!condition) {
        std::cerr << context << '\n';
        std::abort();
    }
}

struct SingleSlotTest {
    struct Value { unsigned number = 0; };
    dsp_lab::rt::SpscQueue<Value, 1> queue;
};

void testSingleSlot() {
    SingleSlotTest fixture;
    auto& queue = fixture.queue;
    require(queue.tryPeek() == nullptr, "new queue is empty");
    auto* slot = queue.tryReserve();
    require(slot != nullptr, "single-slot capacity is usable");
    slot->number = 15;
    require(queue.tryPeek() == nullptr, "reserved slot remains invisible");
    require(queue.tryReserve() == slot, "abandoned reservation can be reused");
    slot->number = 21;
    queue.publish();
    require(queue.tryReserve() == nullptr, "published slot prevents overfill");
    const auto* read = queue.tryPeek();
    require(read && read->number == 21, "peek sees the published payload");
    require(queue.tryPeek() == read, "peek retains the front payload");
    require(queue.tryReserve() == nullptr, "a peek does not release its slot");
    queue.consume();
    require(queue.tryPeek() == nullptr, "consuming the only slot leaves empty");
    require(queue.tryReserve() == slot, "consuming releases storage for reuse");
}

void testFullCapacity() {
    dsp_lab::rt::SpscQueue<unsigned, 8> queue;
    for (unsigned batch = 0; batch < 64; ++batch) {
        for (unsigned item = 0; item < 8; ++item) {
            auto* slot = queue.tryReserve();
            require(slot != nullptr, "all slots in a multi-slot queue are usable");
            *slot = batch * 8 + item;
            queue.publish();
        }
        require(queue.tryReserve() == nullptr, "queue is full at its advertised capacity");
        for (unsigned item = 0; item < 8; ++item) {
            const auto* slot = queue.tryPeek();
            require(slot && *slot == batch * 8 + item, "full queue drains in FIFO order");
            queue.consume();
        }
        require(queue.tryPeek() == nullptr, "drained queue is empty");
    }
}

void testContiguousSpans() {
    dsp_lab::rt::SpscQueue<unsigned, 8> queue;
    std::size_t count = 99;
    require(queue.tryPeek(count) == nullptr && count == 0, "empty peek overwrites span count");
    auto* span = queue.tryReserve(count);
    require(span && count == 8, "new queue exposes all slots in a single span");
    for (unsigned item = 0; item < 5; ++item) span[item] = item;
    require(queue.tryPeek(count) == nullptr && count == 0, "unpublished span is invisible");
    queue.publish(5);

    const auto* readable = queue.tryPeek(count);
    require(readable && count == 5 && readable[2] == 2, "publish exposes only an initialized prefix");
    queue.consume(3);
    span = queue.tryReserve(count);
    require(span && count == 3, "reservation truncates at physical write wrap");
    for (unsigned item = 0; item < 3; ++item) span[item] = item + 5;
    queue.publish(3);

    span = queue.tryReserve(count);
    require(span && count == 3, "wrapped reserve stops before unread items");
    for (unsigned item = 0; item < 3; ++item) span[item] = item + 8;
    queue.publish(3);
    require(queue.tryReserve(count) == nullptr && count == 0, "full reserve overwrites span count");

    readable = queue.tryPeek(count);
    require(readable && count == 5, "peek truncates at physical read wrap");
    for (unsigned item = 0; item < count; ++item)
        require(readable[item] == item + 3, "unread prefix retains FIFO order across partial consume");
    queue.consume(count);
    readable = queue.tryPeek(count);
    require(readable && count == 3, "peek exposes remainder after wrap");
    for (unsigned item = 0; item < count; ++item)
        require(readable[item] == item + 8, "wrapped prefix retains FIFO order");
    queue.consume(count);
    require(queue.tryPeek(count) == nullptr && count == 0, "consuming complete spans leaves empty");
}

struct Frame {
    std::uint32_t sequence = 0;
    std::array<std::uint32_t, 32> samples{};
};

std::uint32_t sampleWord(std::uint32_t sequence, std::size_t index) {
    return sequence * 2654435761u ^ static_cast<std::uint32_t>(index * 0x13579u);
}

template <std::size_t Capacity>
void testConcurrentHandoff() {
    dsp_lab::rt::SpscQueue<Frame, Capacity> queue;
    constexpr std::uint32_t count = 200000;
    std::thread producer([&] {
        for (std::uint32_t sequence = 1; sequence <= count;) {
            std::size_t available;
            Frame* slots = queue.tryReserve(available);
            if (!slots) {
                std::this_thread::yield();
                continue;
            }
            const auto batch = std::min<std::size_t>({available, count + 1 - sequence, 13});
            for (std::size_t item = 0; item < batch; ++item, ++sequence) {
                auto& slot = slots[item];
                slot.sequence = sequence;
                if (sequence % 127 == 0)
                    std::this_thread::yield();
                for (std::size_t i = 0; i < slot.samples.size(); ++i)
                    slot.samples[i] = sampleWord(sequence, i);
            }
            queue.publish(batch);
        }
    });

    for (std::uint32_t sequence = 1; sequence <= count;) {
        std::size_t available;
        const Frame* slots = queue.tryPeek(available);
        if (!slots) {
            std::this_thread::yield();
            continue;
        }
        const auto batch = std::min<std::size_t>(available, 7);
        for (std::size_t item = 0; item < batch; ++item, ++sequence) {
            const auto& slot = slots[item];
            require(slot.sequence == sequence, "concurrent sequence is contiguous and ordered");
            if (sequence % 131 == 0)
                std::this_thread::yield();
            for (std::size_t i = 0; i < slot.samples.size(); ++i)
                require(slot.samples[i] == sampleWord(sequence, i), "leased payload is complete and immutable");
        }
        queue.consume(batch);
    }
    producer.join();
    require(queue.tryPeek() == nullptr, "concurrent handoff drains the queue");
}

} // namespace

int main() {
    testSingleSlot();
    testFullCapacity();
    testContiguousSpans();
    testConcurrentHandoff<1>();
    testConcurrentHandoff<32>();
    std::cout << "SPSC queue contracts passed\n";
}
