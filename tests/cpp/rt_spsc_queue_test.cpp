#include <dsp_lab/rt_spsc_queue.hpp>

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
        for (std::uint32_t sequence = 1; sequence <= count; ++sequence) {
            Frame* slot = queue.tryReserve();
            while (!slot) {
                std::this_thread::yield();
                slot = queue.tryReserve();
            }
            slot->sequence = sequence;
            if (sequence % 127 == 0)
                std::this_thread::yield();
            for (std::size_t i = 0; i < slot->samples.size(); ++i)
                slot->samples[i] = sampleWord(sequence, i);
            queue.publish();
        }
    });

    for (std::uint32_t sequence = 1; sequence <= count; ++sequence) {
        const Frame* slot = queue.tryPeek();
        while (!slot) {
            std::this_thread::yield();
            slot = queue.tryPeek();
        }
        require(slot->sequence == sequence, "concurrent sequence is contiguous and ordered");
        if (sequence % 131 == 0)
            std::this_thread::yield();
        for (std::size_t i = 0; i < slot->samples.size(); ++i)
            require(slot->samples[i] == sampleWord(sequence, i), "leased payload is complete and immutable");
        queue.consume();
    }
    producer.join();
    require(queue.tryPeek() == nullptr, "concurrent handoff drains the queue");
}

} // namespace

int main() {
    testSingleSlot();
    testFullCapacity();
    testConcurrentHandoff<1>();
    testConcurrentHandoff<8>();
    std::cout << "SPSC queue contracts passed\n";
}
