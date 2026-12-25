# Per-size prepared FFT bank (explicit opt-in)

Include `<dsp_lab/runtime_prepared_fft_bank.hpp>` and link `DSPLab::runtime`.
`PreparedRadix2FFTBank<MinSize,MaxSize,T>` owns one existing
`PreparedRadix2FFT<N,T>` per supported power-of-two N. Template order is
**minimum capacity, maximum capacity, scalar type**; T defaults to float.
An existing double consumer must select double explicitly.

This is a bank-only ordinary-complex policy, separate from the finite-component
wrapper. It changes no provider, setup formula, N, normalization, history,
cadence, window, sample queue or audio delay. Each child invokes the original
combined `runPrefix`. Existing default FFT selections remain unchanged.

## API, ownership and units

```cpp
template<std::size_t MinSize,std::size_t MaxSize,class T=float>
class PreparedRadix2FFTBank {
 public:
  using Complex=std::complex<T>;
  static constexpr std::size_t capacity() noexcept;
  static constexpr std::size_t minimumSize() noexcept;
  static constexpr std::size_t planCount() noexcept;
  struct Statistics {
    std::array<std::uint64_t,planCount()> runsBySize{};
    std::uint64_t rejectedCalls=0;
  };
  bool prepare(std::size_t maximum=MaxSize) noexcept;
  void reset() noexcept;
  bool prepared() const noexcept;
  std::size_t size() const noexcept;
  std::size_t preparedPlanCount() const noexcept;
  Statistics statistics() const noexcept;
  void resetStatistics() noexcept;
  bool runPrefix(Complex*,std::size_t available,std::size_t N,bool inverse=false) const noexcept;
  bool run(Complex*,std::size_t available,bool inverse=false) const noexcept;
  bool forward(Complex*,std::size_t available) const noexcept;
  bool inverse(Complex*,std::size_t available) const noexcept;
  bool forward(Complex*,std::size_t available,std::size_t N) const noexcept;
  bool inverse(Complex*,std::size_t available,std::size_t N) const noexcept;
  // Corresponding std::array<Complex,MaxSize>& overloads omit available.
  bool readPreparedRoot(std::size_t N,std::size_t index,Complex& output) const noexcept;
  bool readPreparedReverse(std::size_t N,std::size_t index,std::size_t& output) const noexcept;
};
```

Capacities must be ordered powers of two, at least 2, with
`MaxSize <= max(size_t)/2`; T is exactly float or double. Invalid template
arguments fail compilation. All owners/tables/state are inline, without heap
ownership, borrowed tables or hidden global state. 64…8192 uses eight different
capacities, not eight maximum-capacity objects.

`prepare(maximum)` is setup-only and serialized against all access. It accepts
supported powers in `[MinSize,MaxSize]`, prepares each child through maximum
using the original setup, invalidates higher children, publishes readiness last
and clears counters. Invalid maximum returns false before modifying prior
preparation or counters. Each internal child receives its own validated
compile-time capacity; under the current original prepare contract these
internal geometry calls cannot reject. No allocation-failure path is added.
Setup uses original T sine/cosine and can affect FP flags/trap timing.

`size()` is the published maximum, zero when unprepared.
`preparedPlanCount()` reports actual ready children through that maximum.
`reset()` invalidates every child and clears counters, without erasing
inaccessible old tables. It resets no signal history. Smaller/larger preparation
is allowed while processing is suspended.

`runPrefix` checks readiness, supported N no greater than size, pointer and
`available >= N` before dispatch/sample writes. N and available count actual
complex objects, not bytes. Their accessible lifetime belongs to the caller.
Unsupported N returns false unchanged; it is never rounded or replaced by
another geometry. Accepted calls modify exactly `[0,N)` in natural order;
forward is unnormalized and inverse uses the original `T(1)/T(N)`. Suffixes are
untouched. `run` without N selects size(). No rescaling or sanitation is added.
Sample-content handling, including overflow/nonfinite values, remains the
ordinary complex contract. Parent/paired range and alias guards remain separate.
Processing has no allocation, lock, I/O, transcendental or lazy setup; dispatch
and counters are included in its actual cost.

`runsBySize[i]` counts completed calls at `N=MinSize*2^i`, both directions.
`rejectedCalls` counts rejected run calls. Counters saturate at `UINT64_MAX`;
they are FFT-call counts, not samples, seconds, instructions or cache misses.
Diagnostic reads add no runs. `resetStatistics()` clears counts only. No fake
finite/fallback/default counter traits are supplied. Because const transforms
mutate these real counters, serialize processing/statistics access on a bank.
Unsynchronized separate-buffer sharing of bank counters is not permitted.

## Read-only actual-table witnesses

The original prepared plan additionally provides setup-only copies:

```cpp
bool readPreparedRoot(std::size_t index,Complex& output) const noexcept;
bool readPreparedReverse(std::size_t index,std::size_t& output) const noexcept;
```

They copy one actual stored entry, expose no private layout or borrowed pointer,
and preserve output on unprepared/invalid reads. Root indices are below
preparedSize/2, reversal indices below preparedSize. Bank versions first select
an actually prepared N and apply the child's bounds. Serialize against setup.
No original fields or method bodies change.

Tests compare actual child root k to maximum-plan root `k*(P/N)` bit for bit,
and child reversal i to maximum reversal i shifted by `log2(P)-log2(N)`.
The latter is an integer identity. Power-of-two angle scaling suggests equal
twiddles but does not prove actual libm/constant-folded bits. Even equal tables
do not prove equal output: capacity specialization/dispatch can change unrolling,
contraction, complex lowering and code placement. Keep production FP/FZ flags
and the complete original FFT boundary. Do not force flags to pass equality.

The locality hypothesis is unmeasured: double N1024 through P8192 reads
last-stage roots at 128-byte spacing instead of contiguous 16-byte roots. With
64-byte lines that models roughly 32 KiB versus 8 KiB of root line storage.
Reversal reads are already contiguous and do not gain a smaller footprint.
Cache geometry, callback state and larger dispatch/code can change any result.
This hypothesis does not explain an earlier A55 spike from a newer trace on
another observed CPU path.

Owned capacities sum to `2*MaxSize-MinSize`. Assuming 8-byte size_t and 16-byte
double complex, 64…8192 tables total 261120 bytes versus 131072 for one maximum
plan, before per-plan fields, padding, bank state and real counters: about 1.9922
times table capacity, not 8 times. Setup nearly doubles and each owner costs
more memory/code. Tests print actual object sizes separately; this is not a
whole-plugin memory or CPU claim.

The mechanism reuses DSP Lab's existing MIT FFT setup/body. Background:
Cooley and Tukey (1965), DOI
[10.1090/S0025-5718-1965-0178586-1](https://doi.org/10.1090/S0025-5718-1965-0178586-1),
and Smith, *Mathematics of the Discrete Fourier Transform*, second edition
(2007). No external implementation or performance result is imported.

## Example and qualification

[cpp_prepared_fft_bank.cpp](../../examples/cpp_prepared_fft_bank.cpp) prepares
the eight double plans, runs N1024 forward/inverse and reports actual calls.
Paired integration is `PairedRealFFT<8192,double,PreparedRadix2FFTBank<64,8192,double>>`.

Run `python -m unittest discover -s tests -p test_runtime_prepared_fft_bank.py -v`.
The source specifies all eight sizes, float/double, actual table bits, full
forward/inverse bits against the maximum original plan, impulse/dyadic/
signed-zero/quiet/subnormal data, RNE and ARM FZ0/FZ1 (SSE FTZ0/FTZ1, DAZ off),
default/off contraction, suffix/invalid transactions, ordinary exceptional
content, reset/reprepare, real counters, paired PlanType, geometric storage,
C++ allocation hooks and the example. Invalid capacities/types must not compile.
Getter-only source projection preserves the earlier finite/prepared body.

This guide specifies checks, not passing results. Changed table/output bits
are retained strict failures; no tolerance replaces them. Bank-only and
finite-only consumer trials stay separate. Old-default complete-output parity,
the optional consumer's existing unfitted quality/quiet-band/pitch/formant/
automation/stereo/reset/tail gates and full target callback headroom/deadline
gates remain mandatory. No CPU, physical delay, listening, default or production
acceptance is claimed.
