# Bounded single-producer/single-consumer queue


`rt::SpscQueue<T, Capacity>` in `<dsp_lab/rt_spsc_queue.hpp>` transfers fixed-size
payloads between one producer and one consumer. The queue starts empty and
contains `Capacity` usable slots. Capacity is a nonzero power of two, and `T`
must support list initialization from `{}` and be trivially copyable. Construct
and destroy the queue off the real-time thread while neither actor can access it.

| Actor | Operation | Contract |
| --- | --- | --- |
| Producer | `T* tryReserve() noexcept` | Obtain the next empty slot or null when full. Fill the payload in place. |
| Producer | `T* tryReserve(std::size_t& count) noexcept` | Obtain the contiguous empty span at the write cursor. Writes its size to `count`, or zero and returns null when full. |
| Producer | `void publish() noexcept` | Publish the reserved slot after filling it. Stop accessing the slot before publishing. |
| Producer | `void publish(std::size_t count) noexcept` | Publish the initialized prefix of a reserved span. |
| Consumer | `const T* tryPeek() noexcept` | Obtain the oldest published slot or null when empty. Read the payload in place. |
| Consumer | `const T* tryPeek(std::size_t& count) noexcept` | Obtain the contiguous published span at the read cursor. Writes its size to `count`, or zero and returns null when empty. |
| Consumer | `void consume() noexcept` | Release the peeked slot. Stop accessing the slot before consuming. |
| Consumer | `void consume(std::size_t count) noexcept` | Release the read prefix of a peeked span. |

Only one span can be reserved or peeked by each actor at a time. A span ends
at physical wrap even if further items are available after wrap. Publish and
consume each require a preceding successful reserve and peek, respectively.
The committed count must be positive and cannot exceed the returned span
size. The no-argument operations commit one item. Prefix operations end the
current access. Call reserve or peek again to inspect the next span. Dropping
a reservation without publishing leaves the queue unchanged. The producer
must initialize all fields it exposes each time, as slot contents may survive
reuse.
Keep any pointed-to assets valid for the entire access separately.

Acquire/release on always-lock-free cursors transfers slot access in FIFO
order. The operations do no allocation, copies, system calls, waiting or
retrying. Callers own wakeups, full/empty handling, scheduling, reset, and the
meaning of timestamps and latency. Audio requests and results can travel in
separate queues with opposite producer and consumer roles.

```cpp
#include <dsp_lab/rt_spsc_queue.hpp>

struct Request { unsigned firstFrame; unsigned frames; };

int main() {
    dsp_lab::rt::SpscQueue<Request, 4> requests;
    // Producer side.
    auto* request = requests.tryReserve();
    if (!request) return 1;
    *request = {128, 64};
    requests.publish();

    // Consumer side.
    const auto* pending = requests.tryPeek();
    if (!pending || pending->firstFrame != 128 || pending->frames != 64) return 2;
    requests.consume();
    return requests.tryPeek() != nullptr;
}
```


This component and its tests retain the maintained DSP Lab implementation at
`567bd58a2ed590b79abbea3cfca752ad74a2e2ac`. The optional
[bounded worker](bounded-worker.md) composes it without a callback-side wait.
