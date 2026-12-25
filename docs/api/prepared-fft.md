# Prepared prefix FFT (C++17, explicit opt-in)

Include `<dsp_lab/runtime_prepared_fft.hpp>` and link `DSPLab::runtime`.
`PreparedRadix2FFT` is an optional, header-only radix-2 complex transform for a
caller-owned prefix whose length can change between transforms. It introduces
no Python dependency, external FFT backend, window, sample queue or audio delay.
Existing FFT APIs and the aggregate runtime header remain unchanged.

```cpp
template<std::size_t MaxSize, class T=float> class PreparedRadix2FFT {
 public:
  using Complex = std::complex<T>;
  static constexpr std::size_t capacity() noexcept;
  bool prepare(std::size_t preparedSize) noexcept;
  void reset() noexcept;
  bool prepared() const noexcept;
  std::size_t size() const noexcept;

  bool run(Complex* values, std::size_t available, bool inverse=false) const noexcept;
  bool runPrefix(Complex* values, std::size_t available,
                 std::size_t logicalSize, bool inverse=false) const noexcept;
  bool forward(Complex* values, std::size_t available) const noexcept;
  bool inverse(Complex* values, std::size_t available) const noexcept;
  bool forward(Complex* values, std::size_t available, std::size_t logicalSize) const noexcept;
  bool inverse(Complex* values, std::size_t available, std::size_t logicalSize) const noexcept;
  // Corresponding std::array<Complex,MaxSize>& overloads omit `available`.
};
```

`MaxSize` is a compile-time power of two at least 2, at most
`std::numeric_limits<std::size_t>::max()/2`. `T` is exactly `float` or `double`.
Invalid template arguments fail at compile time. Object capacity is always
`MaxSize`, independent of the current prepared size. Owned storage comprises
`MaxSize` bit-reversal indices, `MaxSize/2` complex twiddles, and two size fields;
there is no heap storage or borrowed table lifetime. Large plans belong in
appropriately sized caller storage rather than a constrained callback stack.

`prepare(preparedSize)` accepts powers of two in `[2, MaxSize]`. It prepares
bit reversal and forward twiddles with `T` arithmetic and `std::cos/std::sin`,
returns `true` on success, and performs no allocation. A rejected size returns
`false` before changing any prior preparation, including its tables and size.
Prepare while processing is stopped. Preparing the maximum needed size once
allows every smaller power-of-two transform without further preparation.

`size()` is zero in the default/unprepared state, otherwise the accepted
prepared size. `prepared()` reports whether `size()` is nonzero. There is no
signal history. `reset()` explicitly returns to the unprepared state without
erasing inaccessible tables or changing any caller buffer. A later successful
`prepare` can reuse the object. Changing preparation can shrink the maximum
accepted logical prefix.

`run`/two-argument pointer `forward`/`inverse` transform `size()` values.
`runPrefix` and three-argument pointer `forward`/`inverse` select a logical
power-of-two length in `[2, size()]`. Input and output are natural order. Forward
uses the negative exponent without normalization; inverse uses the positive
exponent and scales by the logical prefix's `1/N`. `available` is a count of
actual accessible `Complex` objects, not bytes, and must be at least `N`; the
caller must provide a non-null pointer valid for that count. Array overloads
operate on the real `std::array<Complex,MaxSize>` object; a shorter actual array
can use its `.data()` and `.size()`. No type-punning array conversion is needed.

An unprepared plan, null pointer, invalid logical size, or insufficient available
count returns `false` before reading or writing any sample. Otherwise the call
returns `true` and modifies exactly `[0,N)`, leaving `[N,available)` untouched.
Available counts beyond `N` do not expand the operation. Counts cannot validate
the caller's actual object lifetime or allocation. Nonfinite values and overflow
are processed with ordinary `std::complex<T>` arithmetic; there is no implicit
sanitization or transactional failure for sample content.

Processing reuses prepared roots at stride `preparedSize/stageLength` and derives
the prefix permutation by shifting prepared reversed indices by
`log2(preparedSize)-log2(N)`. It performs no allocation, locking, I/O,
transcendental calls or lazy preparation. The combined method retains
permutation, butterflies and inverse scaling together. It draws its butterfly
formula and setup precision from the maintained fixed-size `Radix2FFT` plan,
without changing or routing through that established entry point. Sharing its
tables does not add sample delay; a surrounding STFT or analysis window retains
the caller's acquisition, buffering and latency policy.

Separate threads may use a const prepared plan with independent sample buffers.
The caller must serialize `prepare` and `reset` against every access to the same
plan, and serialize transformations that share a buffer. There is no hidden
global mutable state.

Compiler contraction, optimization boundaries and math libraries can change
results relative to the fixed-size plan, even when formulas select the same
twiddles. The prefix plan is a separate opt-in algorithm boundary, with explicit
`T` precision and no forced FMA, reassociation or fast-math policy. Preserve the
consumer's production arithmetic settings and test its complete engine before
promotion. A standalone exact comparison does not establish consumer parity,
hardware behavior, CPU improvement, latency equivalence or listening acceptance.

An additive `tryRunFinitePrefix(Complex*,available,N,inverse=false)` checks a
conservative finite domain before any write and uses explicit component twiddle
products. It does not replace the literal original `runPrefix`. The separate
[finite prepared-plan API](finite-prepared-fft.md) documents its bound, source
proof, nonmutating decline, explicit original-path fallback wrapper and FP
limitations. Existing prepared-plan users do not automatically select it.

Two setup-only diagnostic copies, `readPreparedRoot(index,Complex&)` and
`readPreparedReverse(index,size_t&)`, expose single actual stored entries.
Unprepared/out-of-range reads return false and preserve output. Root indices
are below preparedSize/2 and reversal indices below preparedSize. Serialize
against setup; no table pointer, field-layout promise or original-body change
is introduced. The separate [per-size bank](prepared-fft-bank.md) uses these
copies for actual table-bit witnesses while retaining the ordinary FFT body.

## Runnable synthetic example

```cpp
#include <dsp_lab/runtime_prepared_fft.hpp>
#include <array>
using Plan = dsp_lab::runtime::PreparedRadix2FFT<4096, float>;
Plan plan;
std::array<Plan::Complex,4096> values{};
// Setup while processing is stopped:
const bool ready = plan.prepare(4096);
// During processing, prefix size can vary without prepare/cos/sin/allocation:
const bool transformed = ready && plan.forward(values, 128);
const bool restored = transformed && plan.inverse(values.data(), values.size(), 128);
```

From the DSP Lab checkout, using the installed package's headers:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_prepared_fft.cpp -o /tmp/dsp-lab-prepared-fft
/tmp/dsp-lab-prepared-fft
```

`DSP_LAB_BUILD_EXAMPLES=ON` also builds `dsp-lab-prepared-fft-example`.
The installed-package consumer in `examples/CMakeLists.txt` builds
`cpp-prepared-fft`; the source archive includes this example and guide, and wheels
include the header through the existing runtime header resource rule.

## Behavioral validation

`tests/test_runtime_prepared_fft.py` compiles the native contract test under
default, disabled and fast contraction, all with `-fno-fast-math`. Tests prepare
4096 once and process sizes 64/128/256/512/1024/2048/4096 for `float` and `double`.
An additional once-prepared 8192-capacity plan exercises 4096/8192-entry prefixes
in both precisions, checks a compile-time owned-storage bound, and supplies the
allocation-free size sweep through 8192.
They check impulse and complex-tone analytic bins, deterministic random data,
both fresh forward/inverse directions against selected independent long-double
DFT bins, the maintained fixed plan across every output, and full round trips.
Each matrix row reports how many of its six fixed-plan comparisons are bitwise
exact and its measured errors. Numerical correctness has a predeclared absolute
bound `32*epsilon(T)*log2(N)*max(1,input_L1)` (divided by `N` for inverse);
round trips use `64*epsilon(T)*log2(N)*max(1,input_L1)/N`. Neither bound is fitted
to output or a consumer acceptance threshold.

Additional checks cover every suffix sentinel bit, actual shorter pointer
buffers, invalid sizes/counts/null/unprepared execution without mutation,
rejected preparation retaining the prior plan exactly, smaller re-preparation,
reset/reuse, sizes 2/4/8/16/32 and zero allocations during setup/reset/processing
with a positive-control allocation hook. CMake adds separate disabled/fast
contraction contract targets through `DSP_LAB_BUILD_TESTS=ON`. These are shared
kernel correctness and ownership checks, with no whole-plugin claim.
The [local validation record](../validation/prepared-fft.json) retains source
hashes, compiler settings, observed exact-comparison counts and qualification
limits.
