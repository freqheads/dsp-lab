# Exact finite unary value cache

`<dsp_lab/runtime_exact_unary_cache.hpp>` provides
`dsp_lab::runtime::ExactUnaryCache<Float>` for repeated evaluations of one pure
unary transform. It is optional and changes no runtime default. `Float` must be
native IEEE binary32 `float` or binary64 `double`, with the IEEE representation
in the native integer byte order. Unsupported sample types fail at compilation.
No object padding is inspected or compared.

```cpp
#include <dsp_lab/runtime_exact_unary_cache.hpp>
#include <cmath>
dsp_lab::runtime::ExactUnaryCache<double> pitchRatio;
auto exp2Value=[](double argument) noexcept -> double {
    return std::exp2(argument);
};
pitchRatio.reset(); // While preparing/resetting the owning processor.
const double ratio=pitchRatio.evaluate(semitones/12.,exp2Value);
```

See the [complete example](../../examples/cpp_exact_unary_cache.cpp). Build and
run the focused checks from a checkout:

```sh
c++ -std=c++17 -O2 -Isrc/dsp_lab/include examples/cpp_exact_unary_cache.cpp -o /tmp/dsp-lab-unary-cache
/tmp/dsp-lab-unary-cache
python -m unittest discover -s tests -p test_runtime_exact_unary_cache.py -v
```

## API and ownership

`Float evaluate(Float input, Unary&& unary) noexcept` requires a callable that
is `noexcept` and returns exactly `Float` by value. The caller chooses all units,
clamping, coefficient design, smoothing, cadence and transform arithmetic. This
cache never approximates the supplied function or changes its input expression.

A fresh owner has no value. `bool hasValue() const noexcept` reports whether the
last evaluation installed a finite key/result pair. `void reset() noexcept` and
`void invalidate() noexcept` both clear the valid flag and stored integer key and
result. Copies retain the entry and remain subject to the same lifetime contract.

Dedicate each instance to one pure function and unchanged context. Reset when
preparing/resetting its processor, changing function or context, or changing the
floating-point environment. Use separate instances for independent transforms.
There is no function/context identity check or FP-mode query in the hot path.
A setup-thread query does not certify another thread's environment. Serialize
all access, including queries/reset/copies, and do not reenter the same cache
from its callable.

## Exact value and nonfinite behavior

Keys use complete input bits, including the sign of zero. A finite hit returns
the exact finite result bits stored by the last miss and does not call `unary`.
A miss first invalidates the prior entry, then invokes `unary` exactly once with
the unchanged argument. It installs an entry only when both input and result
are finite. Nonfinite input always invokes the ordinary callable, and nonfinite
input or output always leaves the cache invalid. The callable's result is
returned unchanged. Finite subnormals may be keys/results when the caller's
stable arithmetic environment allows them.

Finite classification inspects integer exponent bits after same-size `memcpy`.
It performs no floating comparison or arithmetic on a signaling NaN before
calling the ordinary function. This is a value cache: it does **not** reproduce
function invocation counts, errno, FP exception flags, trap/event timing or any
other side effects of skipped calls. A function whose returned value depends
on such effects does not meet the pure/stable-context precondition.

The cache allocates nothing, acquires no locks, performs no I/O, changes no FP
control, waits on no thread, starts no worker and adds no audio history or queue.
The callable must itself meet the processor's real-time constraints; `noexcept`
alone cannot certify absence of allocation, locks or I/O. There is no new sample
latency. Sizes are implementation-dependent; the native ARM64 test observes
12 bytes for float and 24 for double.

## Validation and limits

Tests compare every return with the exact ordinary function in the same build
and FP environment. They cover signed-zero/adjacent keys, finite extremes and
subnormals, NaNs including signaling encodings, infinities, invalidation/copies,
function-call counts, context/reset changes and exp2 control sequences. Native
ARM tests exercise RNE with FZ0/1 using fresh/reset owners for each environment.
Portable targets exercise their native supported environment. Production/default
and disabled contraction each retain their ordinary expression semantics; a
canonical fixed argument grid is also compared across builds. Controller
arithmetic may legitimately generate different arguments under different
contraction policies.

Changing function/context/FP mode without reset is outside the contract. These
finite tests do not certify arbitrary host thread/FP lifetimes, ABI formats or
other compilers/platforms. They establish no whole-plugin CPU saving, callback
deadline, signal quality or monitoring delay. Consumers must test their complete
composition before enabling this optional mechanism.
