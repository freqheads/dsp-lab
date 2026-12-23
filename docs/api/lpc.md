# Causal LPC source/filter primitives (C++17)

Include `<dsp_lab/runtime_lpc.hpp>` explicitly and link `DSPLab::runtime`.
These analysis/filter mechanisms contain no pitch detector, voice model,
parameter mapping, audio buffer, or plugin policy. They use bounded stack/member
storage, acquire no locks, perform no I/O, allocate no memory and throw no
exceptions, including during analysis and reset. Callers serialize mutable
instances; independent channels need separate filters.

```cpp
namespace rt = dsp_lab::runtime;
struct LpcModel {
    static constexpr std::size_t maxOrder = 24;
    std::size_t order = 0;
    std::array<double, 25> a{1.};
    double predictionError = 0.;
    bool valid = false;
};
bool analyzeLpc(const double* chronologicalSamples, std::size_t count,
                std::size_t order, double relativeDiagonalLoad,
                double reflectionLimit, LpcModel& output) noexcept;
class LpcInverse {
public:
    void reset() noexcept;
    bool process(double input, const LpcModel&, double& output) noexcept;
};
class WarpedAllPole {
public:
    void reset() noexcept;
    bool process(double excitation, const LpcModel&, double lambda,
                 double& output) noexcept;
};
```

## Analysis and coefficient convention

Samples are a caller-owned chronological span, oldest first, in linear amplitude.
The function reads without modifying them. Supply **already windowed** past
samples if a window is desired; there is no implicit window, mean subtraction,
normalization, resampling or lookahead. `count > order`, and `order` is 1–24.
Work is `O(count*order + order²)`; callers choose a bounded count and update
cadence suitable for their thread budget. All intermediate arrays have 25
entries regardless of count. `long double` intermediates have the precision
provided by the platform; extended precision is not promised.

The biased autocorrelation uses the **same denominator at every lag**:

```text
r[k] = sum(i=k..count-1, x[i]*x[i-k]) / count
r[0] *= 1 + relativeDiagonalLoad
```

`relativeDiagonalLoad` is finite and nonnegative. Levinson recursion computes
reflection coefficient `k = -(r[m] + sum(a[j]*r[m-j])) / error`, clips it to
`[-reflectionLimit, +reflectionLimit]`, updates the predictor polynomial, then
sets `error *= 1-k*k`. `reflectionLimit` is finite and strictly between 0 and 1.
The returned convention is `a[0]=1` and:

```text
e[n] = x[n] + sum(k=1..order, a[k]*x[n-k])
```

`predictionError` is the final **loaded, reflection-limited recursion variance**,
in squared input-amplitude units. It is not a measured residual RMS or an exact
minimum-MSE claim when reflection clipping occurs. No gain compensation is
applied to either filter. Remaining array entries above the order are zero.

Success replaces `output` and sets `valid=true`. Null input, invalid settings,
nonfinite samples/arithmetic, zero energy, or nonpositive/unrepresentable final
error return `false` and leave the entire previous model unchanged. Very small
energy can underflow and be rejected. No tolerance silently turns a negative
variance into valid evidence.

## Causal filters, state and failures

`LpcInverse` retains the last 24 accepted input samples, including when the
current model order is smaller. `WarpedAllPole` retains all 24 all-pass states.
Thus increasing order does not reactivate stale unused history. Construction
and `reset()` initialize every state to zero. Coefficient/model changes retain
history; callers choose update and smoothing policy. Instances own no external
pointers, are ordinary independent value objects, and may be copied for state
snapshots.

The synthesis filter solves:

```text
y[n] + sum(k=1..order, a[k] * D_lambda^k(y)[n]) = excitation[n]
D_lambda(z) = (z^-1-lambda)/(1-lambda*z^-1)
```

For fixed coefficients and `lambda=0`, this is ordinary all-pole synthesis and
the algebraic inverse of `LpcInverse`. Nonzero finite `|lambda|<1` warps the
frequency response. The affine solve uses the old all-pass states, including
its nonzero direct feedthrough; it does not approximate the recursion by
inserting a unit delay. A denominator whose magnitude is at most
`64*double_epsilon*(1 + sum(abs(a[k]*(-lambda)^k)))` is rejected.

A filter rejects an invalid model flag/order, `a[0] != 1`, nonfinite active
coefficients, negative/nonfinite prediction error, nonfinite input/output/state
updates, and invalid/singular warp parameters. **Failure leaves both the output
argument and every filter state unchanged.** There is no implicit reset, clamp,
silence substitution or fallback. Output can alias the input scalar. Callers
own fallback, counters, amplitude bounds and denormal handling.

Use models produced by `analyzeLpc`, or independently verify stable coefficients
before marking a manually constructed model valid. Per-sample processing checks
representation and finiteness; it does not run a Schur stability proof. Fixed
stable all-pole models composed with a stable all-pass mapping remain stable,
but arbitrary rapid model/warp switching has no uniform stability guarantee.
Do not interpolate arbitrary high-order polynomial coefficients assuming they
remain stable. Reflections/other stable-coordinate updates and their cadence
belong to the consuming design.

## Timing, phase and interpretation

These blocks introduce no audio queue or fixed transport delay. Analysis reads
past samples; filters produce the current output directly. IIR phase/group delay,
ringing, model acquisition and coefficient update lag remain observable signal
behavior. Zero queued samples does not establish zero perceptual delay or a
latency-qualified pitch/formant processor.

A first-order all-pass substitution is nonlinear in frequency. The consumer
chooses the mapping into `lambda` and must measure its transfer behavior; this
API does not claim a constant spectral scaling or prescribe semitone controls.
Build without fast-math/reassociation. Caller compiler contraction and floating
precision affect numerical results; bit equality across toolchains is not
promised.

## Runnable example and validation

[`examples/cpp_lpc.cpp`](../../examples/cpp_lpc.cpp) estimates a model from
synthetic past samples, inverse-filters a live continuation, and reconstructs it
with `lambda=0`:

```sh
c++ -std=c++17 -O2 -I "$(python -c 'from dsp_lab.cpp import get_include; print(get_include())')" \
  examples/cpp_lpc.cpp -o /tmp/dsp-lab-lpc-example
/tmp/dsp-lab-lpc-example
python -m unittest discover -s tests -p test_runtime_lpc.py -v
```

Independent tests compare Levinson coefficients against a dense pivoted Toeplitz
solve, check analytic first-order/clipped models, compare the warped filter to
an independently expanded rational transfer, and test zero-warp reconstruction,
order changes, resets, failures/overflow and zero allocations. These are
mathematical/API contracts; they do not qualify any plugin, natural voice,
pitch/formant mapping, listening result or physical audio latency.
