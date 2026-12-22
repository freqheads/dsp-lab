# Worker-owned storage for a real-time reader

`<dsp_lab/rt_resource.hpp>` provides `dsp_lab::rt::SpscResource<T>` for optional
resources that must be allocated and freed away from an audio callback. A worker
owns one `std::unique_ptr<T>`; one reader borrows it through a move-only `Lease`.
This is lifetime protection, not synchronization of concurrent accesses to `T`.
Use a separate consumer protocol for queues, mutable fields and DSP state.

The helper is C++17, header-only, plugin-independent and has no Python dependency.
Use the installed DSP Lab include path or the `DSPLab::runtime` CMake target.
The ordinary package-data and CMake header-directory installation include it.

## API and actor contract

| Method | Actor | Result and rules |
| --- | --- | --- |
| `Lease tryAcquire() noexcept` | Single reader | Empty when unpublished, overlapping/reentrant, or a weak CAS fails spuriously. One attempt, never retries. |
| `bool publish(std::unique_ptr<T>&& next) noexcept` | Single worker | Publishes a fully initialized non-null object only when no old object is owned. Moves `next` only on success; false leaves it unchanged. |
| `bool withdraw() noexcept` | Worker | Atomically removes the published pointer, returning whether it was previously published. A previously acquired lease stays valid. |
| `bool reclaim() noexcept` | Worker | Deletes the owned object only when unpublished and no reader is active. True means storage is empty afterward, including already empty; false requires a later worker attempt. Never waits. |
| `T* workerOwned() noexcept` / const overload | Worker | Access to the owned object, even after withdrawal. Does not authorize unsynchronized mutation while a reader holds it. |
| `bool hasStorage() const noexcept` | Worker | Whether an object is still owned. This is deliberately not an atomic cross-thread status API. |
| `bool published() const noexcept` | Either | Atomic status only. It does not grant pointer access or promise that a following acquisition succeeds. |

A `Lease` is default-constructible, move-only and non-throwing to move/destroy.
It provides `explicit operator bool`, `get()`, `operator*`, `operator->` and
`release() noexcept`. Check it before dereferencing. `release()` is idempotent,
clears only the reader flag and never destroys `T`. Moved-from leases are empty;
their release/destruction cannot clear the destination lease's reader flag.
Pointers/references obtained from a lease are valid only until that lease releases.
Keep the lease across the entire callback operation, including both capture ends.

The worker serializes publication, withdrawal, ownership access and reclamation.
Do not use this with multiple workers or multiple reader actors. A nested reader
is safely rejected, but that does not turn the class into a multi-reader API.
There is no replacement-in-place API: withdraw and reclaim the old object before
publishing its replacement. The caller allocates, initializes and handles
allocation failure before `publish`; the helper itself allocates nothing.

The `SpscResource` object must outlive every lease. **Destruction requires both
actors to be externally quiescent and every lease to have released.** Joining a
worker thread alone does not establish audio-callback quiescence. Its destructor
does not wait; any remaining object is deleted on the destructor's thread.
The consumer must call it off the audio thread after audio has actually stopped.

## Bounded callback work and reclamation

All pointer/flag operations use sequential consistency. The reader first checks
publication as a hint, attempts one weak CAS to claim the flag, and then reloads
the published pointer. **The precheck pointer is never dereferenced.** If the
worker withdrew and reclaimed between the precheck and the claim, the reload
returns null or a valid newer publication. If the reader obtained the old pointer
before withdrawal, its active flag prevents worker deletion until release.
Failed/reentrant CAS returns an empty lease without clearing another lease's flag.

`tryAcquire` uses a weak CAS without retries so targets using exclusive instructions
can skip an optional read on reservation loss. Pointer and bool atomics must be
`is_always_lock_free`; unsupported targets fail at compilation. On an admitted
read, the helper performs one hint load, one CAS, one reload and one release store.
No callback-side allocation, deletion, mutex, retry loop or deferred destructor
queue exists. This is bounded helper work, not a guarantee about OS scheduling,
cache coherence or a caller's accesses to `T`.

Withdrawal stops new access immediately at the pointer reload. It cannot free an
object retained by an existing lease. Reclamation happens on the first worker
`reclaim()` call after publication is null and that lease has released. There is
no time bound if the audio callback never releases or the worker stops polling;
the consumer chooses the worker polling cadence and shutdown protocol.

The class introduces no audio delay or sample processing, has no range/units
mapping, and performs no reset of `T`. Recreated resources are initialized by the
consumer. Its own fixed storage consists of one unique pointer and two atomics;
`sizeof(SpscResource<T>)` is ABI-dependent and excludes `T`'s allocation.

## Runnable example

This example serializes the actors for clarity. In a plugin, publish/reclaim on
its worker and acquire/release in the callback; keep the guard alive until audio
is stopped and all in-flight callbacks finish.

```cpp
#include <dsp_lab/rt_resource.hpp>
#include <memory>
#include <new>

struct OptionalCapture { float sample = 0.f; };

int main() {
    dsp_lab::rt::SpscResource<OptionalCapture> resource;
    // Worker: allocate/initialize off the callback; failure is caller policy.
    std::unique_ptr<OptionalCapture> next(new (std::nothrow) OptionalCapture);
    if (!next || !resource.publish(std::move(next))) return 1;
    {
        // Callback: an empty lease just skips optional capture this time.
        auto lease = resource.tryAcquire();
        if (lease) lease->sample = .5f;
    }
    // Worker: stop new capture, then poll in later worker iterations if needed.
    resource.withdraw();
    if (!resource.reclaim()) return 2;
    return resource.hasStorage() ? 3 : 0;
}
```

## Validation scope

`tests/cpp/rt_resource_test.cpp` checks ownership and failed-publish retention,
move/destruction behavior, reentrancy, a forced held-lease/withdraw/reclaim/republish
sequence, allocator hooks on the reader thread, concurrent acquire/retire stress,
and exhaustive sequentially consistent atomic-boundary schedules. A test-only
`DSP_LAB_DETAIL_RT_RESOURCE_TEST_POINT` macro pauses inside the actual acquisition
before CAS and after successful CAS/before reload, including withdrawal, deletion,
and replacement at the identical allocator address. It vanishes completely when
the macro is undefined, as in production; it is not a supported observer API.
The model also
checks that deliberately reusing the unsafe precheck pointer finds a stale-pointer
counterexample. This is not a hardware proof.
`tests/test_rt_resource.py` compiles that test and this example. Sanitizer and target
code-generation results belong to the validation report; do not infer them from
the existence of these tests.
