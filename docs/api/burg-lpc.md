# Optional Burg LPC analysis (C++17)

Include `<dsp_lab/runtime_burg_lpc.hpp>` explicitly and link `DSPLab::runtime`.
This header returns the existing [`LpcModel`](lpc.md) using classical Burg
forward/backward-error analysis. It is not included by the aggregate runtime
header. Existing Yule–Walker/autocorrelation analysis remains unchanged.

```cpp
namespace rt = dsp_lab::runtime;
template<std::size_t Capacity>
struct BurgLpcScratch {
    static constexpr std::size_t capacity = Capacity;
    std::array<long double, Capacity> forward{};
    std::array<long double, Capacity> backward{};
};
struct BurgLpcDiagnostics {
    double initialMeanSquare = 0.;
    std::array<double, 25> reflection{};
    double maximumAbsoluteRawReflection = 0.;
    std::size_t clippedStages = 0;
};
template<std::size_t Capacity>
bool analyzeBurgLpc(const double* chronologicalSamples, std::size_t count,
                    std::size_t order, double reflectionLimit,
                    BurgLpcScratch<Capacity>& scratch, LpcModel& output,
                    BurgLpcDiagnostics* diagnostics = nullptr) noexcept;
```

## Input, scratch and ownership

The input is a valid caller-owned span of `count` finite `double` samples,
oldest first, in linear amplitude. `order` is 1–24, `count > order`, and
`count <= Capacity`; settings and capacity are checked before any input read.
The finite `reflectionLimit` must be strictly between 0 and 1. There is no
implicit diagonal loading, mean subtraction, window, amplitude normalization,
resampling or lookahead. Supply already windowed samples if desired. A window
changes the residual errors and the estimated model, rather than merely scaling
the returned energy. Consumer code chooses window, mean policy, count, order,
reflection limit and update cadence.

The caller owns `BurgLpcScratch<Capacity>` and can construct it once and reuse it
for every analysis tick. It contains exactly two `Capacity`-entry arrays of
`long double` (plus any normal structure padding). Construction and analysis
allocate no C++ memory. There is no separate preparation, hidden history or
reset requirement. Every call initializes the active scratch prefix from the
current input; a reused workspace has no effect on a subsequent result.
Scratch contents are unspecified after success or failure. Samples and outputs
must not overlap scratch. The caller serializes access; concurrent calls need
separate scratch and outputs. Place large capacities in suitable caller-owned
storage rather than assuming an unlimited thread stack.

Analysis costs `O(count*order + order²)`, with two sample arrays and two fixed
25-entry coefficient arrays. There are no locks, exceptions, I/O, allocation,
audio queues or implicit gain. The analysis function reads past samples and
introduces no fixed audio transport delay. Acquisition and coefficient-update
lag remain the consumer's responsibility; no pitch/formant latency is claimed.

## Recurrences and coefficient convention

Initialize `f[i] = b[i] = x[i]`, `a[0] = 1`, and
`E0 = sum(x[i]²)/count`. At stage `m=1..order`, use the **previous stage's**
errors and the shrinking common span `i=m..count-1`:

```text
raw = -2 * sum(f[i] * b[i-1]) / sum(f[i]² + b[i-1]²)
k = clamp(raw, -reflectionLimit, +reflectionLimit)
f_new[i] = f_old[i] + k * b_old[i-1]
b_new[i] = b_old[i-1] + k * f_old[i]
a_new[j] = a_old[j] + k * a_old[m-j]   (j=1..m-1)
a_new[m] = k
E_new = E_old * (1-k²)
```

The implementation updates the sample arrays in **descending** `i` order so
`b_old[i-1]` survives until needed. Polynomial step-up reads a separate previous
coefficient copy. The clipped reflection drives both residual arrays, the
polynomial and energy recursion; subsequent stages are refitted from those
clipped residuals. There is no unclipped-residual shortcut.

The returned convention matches the existing inverse and synthesis blocks:

```text
a[0] = 1
e[n] = x[n] + sum(j=1..order, a[j] * x[n-j])
predictionError = E0 * product(m=1..order, 1-k[m]²)
```

`predictionError` has squared input-amplitude units and is the **stabilized Burg
recursion estimate**. It is not the measured finite-window residual MSE or an
output normalization gain, especially when clipping binds. Entries of `a`
above `order` are zero. Stage-indexed diagnostics use `reflection[1..order]`;
index zero and entries above order are zero. `maximumAbsoluteRawReflection`
records the largest absolute reflection before clipping; `clippedStages`
counts stages where the bound changed that reflection. Diagnostics do not
alter the analysis path or coefficient result.

Intermediates and scratch use the platform's actual `long double` precision,
which may equal `double`. No amplitude scaling is performed to extend numerical
range. Positive input mean square and final error must be representable as
finite positive `double` values. Build without fast-math or reassociation;
compiler contraction and platform precision can change final bits.

## Success and failure

Success replaces the complete `LpcModel`, sets `valid=true`, and replaces
diagnostics when supplied. **Failure leaves both output objects unchanged**;
scratch may have changed. Null input, invalid settings/capacity, nonfinite
samples/arithmetic, exact silence, energy overflow/underflow, a nonpositive
stage denominator, or unrepresentable final energy return `false`. There is no
implicit lower-order fallback or silent replacement with an identity model.
Positive input energy alone does not guarantee a defined fit at every order:
`{0,1,0}` succeeds at order 1 but reaches a zero denominator at order 2.
The caller supplies a valid storage span; the function cannot prove a pointer's
backing allocation size.

Reflection clipping imposes strictly subunit recursion reflections in the
intermediate representation. Converting a high-order polynomial to `double`
still has finite-precision conditioning limits. The representation checks of
the existing filters do not add a Schur stability proof, and arbitrary rapid
model updates do not gain a uniform time-varying stability guarantee. Consumer
code owns coefficient-update strategy, fallback and accepted amplitude bounds.

Burg is an alternative finite-window estimator. These mathematical contracts
do not establish formant preservation on short noisy windows, explain a
previous consumer failure, or qualify natural voice, plugin topology, mapping,
listening acceptance or hardware performance. A finite-window sine fit also
need not exactly equal the infinite-duration sine polynomial.

## Runnable example and validation

[`examples/cpp_burg_lpc.cpp`](../../examples/cpp_burg_lpc.cpp) fits a synthetic
chronological span, reports clipping, and evaluates the model with the existing
current-model inverse API:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off \
  -I "$(python -c 'from dsp_lab.cpp import get_include; print(get_include())')" \
  examples/cpp_burg_lpc.cpp -o /tmp/dsp-lab-burg-lpc-example
/tmp/dsp-lab-burg-lpc-example
python -m unittest discover -s tests -p test_runtime_burg_lpc.py -v
```

The root CMake project builds `dsp-lab-burg-lpc-example` with
`DSP_LAB_BUILD_EXAMPLES=ON` and off/fast contraction contract tests with
`DSP_LAB_BUILD_TESTS=ON`. The installed-package example target is `cpp-burg-lpc`.
Wheel and CMake installs contain the header without optional dependencies.

Tests use an independent 80-digit Decimal oracle that recomputes forward and
backward polynomial errors directly from the original samples, plus exact
small rational clipped/unclipped cases. Native direct-polynomial witnesses
cover all supported orders and shrinking spans, known AR coefficients,
synthetic noise/whitening and sine properties, scale/polarity/reversal behavior,
prewindowed input, independent Schur step-down, malformed settings/capacity,
silent and undefined stages, failure transactions, reused scratch and zero C++
allocations under both off/fast contraction settings. Sanitizer execution and
packaged-consumer checks are separate validation steps, not audio qualification.
