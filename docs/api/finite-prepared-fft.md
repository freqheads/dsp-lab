# Checked finite-component prepared FFT (explicit opt-in)

Include `<dsp_lab/runtime_finite_prepared_fft.hpp>` and link `DSPLab::runtime`.
`FinitePreparedRadix2FFT` tries a checked component-arithmetic method on the
existing prepared plan, then calls its original `runPrefix` when that method
declines. It owns that plan and reuses its tables and setup. No external FFT
provider, copied setup, window, history, queue, allocation or sample delay is
introduced. The aggregate runtime header and existing FFT selections do not
automatically select this policy.

This is an optional numerical boundary. Explicit scalar products can change
contraction, signed zero, exceptional-value behavior and generated code relative
to a library complex expression. No bitwise, exception-flag, SIMD, CPU or
complete-consumer claim follows from the finite-range argument below.

## APIs and selection

The additive checked method is available on the existing plan:

```cpp
template<std::size_t MaxSize, class T=float> class PreparedRadix2FFT {
 public:
  bool tryRunFinitePrefix(std::complex<T>* values, std::size_t available,
                          std::size_t logicalSize, bool inverse=false) const noexcept;
  // All original declarations remain. The original runPrefix body is literal.
};
```

The explicit wrapper supplies the same pointer/array transform conveniences:

```cpp
template<std::size_t MaxSize, class T=float> class FinitePreparedRadix2FFT {
 public:
  using Plan = PreparedRadix2FFT<MaxSize,T>;
  using Complex = typename Plan::Complex;
  struct Statistics {
    std::uint64_t finiteRuns=0, fallbackRuns=0, rejectedCalls=0;
  };
  static constexpr std::size_t capacity() noexcept;
  bool prepare(std::size_t preparedSize) noexcept;
  void reset() noexcept;
  bool prepared() const noexcept;
  std::size_t size() const noexcept;
  Statistics statistics() const noexcept;
  void resetStatistics() noexcept;
  bool runPrefix(Complex*, std::size_t available, std::size_t N,
                 bool inverse=false) const noexcept;
  bool run(Complex*, std::size_t available, bool inverse=false) const noexcept;
  bool forward(Complex*, std::size_t available) const noexcept;
  bool inverse(Complex*, std::size_t available) const noexcept;
  bool forward(Complex*, std::size_t available, std::size_t N) const noexcept;
  bool inverse(Complex*, std::size_t available, std::size_t N) const noexcept;
  // Corresponding std::array<Complex,MaxSize>& overloads omit `available`.
};
```

`MaxSize`, sample type `T`, preparation, logical prefix geometry and pointer
lifetime requirements are those of the [prepared plan](prepared-fft.md).
`available` and `N` count actual complex objects, not bytes. Forward is
unnormalized with a negative exponent; inverse uses the conjugate roots and
the exact existing `T(1)/T(N)` scaling boundary. Values `[N,available)` remain
untouched. No buffer is borrowed after the call.

The checked method validates, **before any sample write**:

1. Prepared plan, non-null pointer, sufficient extent and power-of-two
   `2 <= N <= preparedSize`.
2. Every input real and imaginary component is finite with absolute value no
   larger than `B = max(T)/(64*N*N)`. The divisions are evaluated successively
   in `T` to avoid overflowing an integer or floating-point `N*N` temporary;
   a nonfinite conversion of `N` declines.
3. Every active root component is finite and has absolute value at most one.
   Checking `roots[k*(preparedSize/N)]`, `0 <= k < N/2`, covers every root used
   by every stage of that prefix. It does not modify or regenerate a root.

The amplitude bound uses the caller's raw linear sample/coefficient units. It
is not a dB, normalization, loudness or audio-quality threshold.

Any decline returns `false` without changing a sample. There is no clamping,
rescaling, input sanitation or partial publication. The method then keeps the
combined permutation/butterfly/scaling boundary, replacing only each complex
twiddle product by the four component products `ac,bd,ad,bc` and two operations
`ac-bd,ad+bc`. It does not force FMA or change compiler flags.

The wrapper first calls that checked method. On `false` it calls the literal
original `Plan::runPrefix(values,available,N,inverse)`. This preserves the
original API's handling of arbitrary content outside the optional domain,
including ordinary nonfinite/overflow complex behavior. Invalid geometry still
returns `false` without sample writes because both paths reject it. The
fallback is the old source method; a new inlining/call context is not a proof
of identical compiled output on every compiler.

`finiteRuns` counts completed checked transforms, `fallbackRuns` completed
original-path transforms, and `rejectedCalls` calls rejected by both paths.
Each counter saturates at `UINT64_MAX`. Statistics are per FFT call, not per
sample, bin, audio callback or second. Rejected optional-domain input that the
ordinary method accepts counts as a fallback. Successful `prepare` and `reset`
clear counters; rejected `prepare` preserves the old plan and counters.
`resetStatistics` leaves preparation intact. `reset` invalidates preparation.
These counters do not identify instructions or establish performance.

The wrapper's counters are mutable, non-atomic state. Serialize all transform,
prepare/reset and statistics access to one wrapper, including const transform
calls. The underlying ordinary plan retains its existing separate-buffer const
sharing contract. No hidden global state, allocation, locking or I/O is added.

`PairedRealFFT` accepts a trailing explicit plan type:

```cpp
using Optional = dsp_lab::runtime::FinitePreparedRadix2FFT<8192,double>;
using Pair = dsp_lab::runtime::PairedRealFFT<8192,double,Optional>;
// PairedRealFFT<8192,double> still names the original PreparedRadix2FFT plan.
```

A supplied plan must provide the same compatible complex sample storage,
`prepared()`, `size()` and const `runPrefix` contract. The paired helper's
method bodies, packing, ratio guards and default type remain unchanged. Choosing
the wrapper does not change lengths, normalization, acquisition support or
caller fallback policy.

## Finite-intermediate argument and its limits

This argument bounds magnitude for ordinary binary32/binary64 arithmetic; it
does not certify transform error, phase/trough selection or complete output
identity. Let each input component be bounded by `B`, with the checked root
components bounded by one. A complex twiddle product has each component at
most twice the incoming component envelope. Adding/subtracting the other
butterfly input gives at most three times that envelope. Enclose the inputs
in the next binary power, at most `2B`, and conservatively allow factor four at
each radix-2 stage. Power-of-two envelopes leave rounding headroom. For
`L=log2(N)` the component envelope is at most `2B*4^L = 2B*N*N`, at most
`max(T)/32` under the declared guard. The individual products/sums fit within
that conservative envelope before inverse normalization. Scaling by `1/N`
cannot increase magnitude. Zero input is handled without needing a positive
envelope. The sequential divisions and actual table checks are part of the
source contract; no unit-modulus approximation is assumed.

Both buffers and roots are checked on every optional call; callers cannot
replace those checks with a previous sample bound. This work is part of the
actual processing cost. The ordinary fallback can overflow or produce NaNs
outside the optional domain, exactly as allowed by the original content
contract. Its output is not silently certified finite by this wrapper.

The mechanism does not alter rounding, FPCR/MXCSR, FZ/FTZ/DAZ, trap masks or
production contraction flags. It accepts signed zeros and subnormals. Their
actual arithmetic follows the caller's environment; a magnitude bound does not
prove their bitwise preservation. Classification of a signaling NaN can raise
an exception or trigger an enabled trap before returning `false`. Guard/setup
work can change floating-point status flags. There is no flag/trap-timing
identity promise, no implicit trap masking and no portable `errno` promise.
Complete consumers must qualify their existing environment and restore rules.

The explicit wrapper rejects fast-math/finite-only builds at compile time.
In those modes the additive checked method in the original header always
declines before a write, because nonfinite classification cannot be trusted;
the existing ordinary API remains available under its old build contract.
Other unsafe math options and unsupported environments require independent
qualification. Availability of a compiler complex-arithmetic flag does not
establish its effect on explicit libc++ recovery code or authorize enabling it.

The combined radix-2 structure and setup are the existing MIT-licensed DSP Lab
implementation. The component identity and conservative magnitude argument
above are stated directly; no external implementation or numerical certificate
was imported. Background references are Cooley and Tukey (1965),
DOI [10.1090/S0025-5718-1965-0178586-1](https://doi.org/10.1090/S0025-5718-1965-0178586-1),
Smith, *Mathematics of the Discrete Fourier Transform*, second edition (2007),
and the C++ [complex-number requirements](https://eel.is/c++draft/complex.numbers).
Compiler semantics require the selected version's
[floating-point documentation](https://clang.llvm.org/docs/UsersManual.html#controlling-floating-point-behavior).
These citations are background, not evidence of target speed or parity.

## Example and validation

[cpp_finite_prepared_fft.cpp](../../examples/cpp_finite_prepared_fft.cpp) prepares
once and performs forward/inverse eight-entry prefixes through a 2048-capacity
double plan, then reports path counts. Build it using the same installed headers
and production arithmetic settings as the consumer. CMake's example option and
the installed-package example project include this target.

Run `python -m unittest discover -s tests -p test_runtime_finite_prepared_fft.py -v`.
The contract source specifies float/double, N2/8/2048/8192, forward/inverse,
impulse/dyadic/signed-zero/quiet/subnormal inputs, RNE and native ARM FZ0/FZ1
(or SSE FTZ0/FTZ1 with DAZ off), compiler-default/off contraction, strict complete
sample bits against the unchanged ordinary plan and selected independent
compensated DFT bins. The strict bit gate is not replaced by the DFT error
screen. It also specifies late-component NaN/Inf/signaling-NaN/range and geometry
rejection transactions, ordinary fallback bits, boundary finiteness, suffixes,
reset/reprepare/statistics, default/trailing paired-plan types, C++ allocation
hooks with a positive control, source-body preservation and unsafe-build rejection.
The allocation hook does not instrument C allocation or operating-system locks.

These are tests to run, not a validation result recorded by this guide. Retain
all changed-bit/failure output under each recipe; do not relax a tolerance or
switch contraction to hide a difference. An optional arithmetic difference
still needs the consumer's existing unfitted output, quiet-band, automation,
stereo, pitch/formant, reset/tail and complete target callback gates before any
promotion. Kernel instruction counts or path counters establish no CPU,
headroom, listening, physical latency or production acceptance.
