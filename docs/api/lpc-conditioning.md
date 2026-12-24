# Optional LPC bandwidth expansion (C++17)

Include `<dsp_lab/runtime_lpc_conditioning.hpp>` explicitly and link
`DSPLab::runtime`. The aggregate runtime header does not include this optional
operation. Existing analysis and filters are unchanged.

```cpp
bool dsp_lab::runtime::expandLpcBandwidth(
    const LpcModel& input, double poleRadiusScale, LpcModel& output) noexcept;
```

The input uses the existing [LPC convention](lpc.md),
`A(z) = 1 + sum(k=1..order, a[k]*z^-k)`. For a finite, dimensionless
`0 < poleRadiusScale <= 1`, the operation replaces each active coefficient with
`a[k]*poleRadiusScale^k`. The caller chooses the scale and any physical
bandwidth/sample-rate mapping. There is no implicit Hz range, model fitting,
normalization, pole extraction, coefficient interpolation or gain control.

In exact arithmetic, every root of the denominator polynomial moves radially
toward zero by that scale, retaining its angle. This does not imply unchanged
measured resonance peaks or timbre. It does not establish stability of an
ill-conditioned rounded polynomial, an output amplitude bound, or stability
under arbitrary model switching. Evaluate the complete consumer separately.

`input.valid` must be true, `order` must be 1–24, `a[0]` must equal one, active
coefficients must be finite, and `predictionError` must be finite and
nonnegative. Inactive entries are retained without validation, matching the
existing model's active-span contract. Success replaces the complete output.
Failure returns false and preserves every output field. Input and output can
refer to the same model. A scale of one copies all fields without arithmetic,
including signed zeros and inactive coefficients.

`predictionError` is copied from the original fit. It is **not recomputed for
the modified polynomial**, is not its measured residual variance, and must not
be treated as a new output-gain estimate. No observation or input samples are
owned or changed. Concurrent calls need separately synchronized outputs.

Each coefficient is multiplied by the scale `k` times using ordinary `double`
arithmetic, rather than first forming a shared power. This avoids losing a
representable coefficient merely because the shared power underflowed before
meeting a large coefficient. Complexity is `O(order²)`, bounded by 300
multiplications at order 24, with one fixed-size temporary model. The final
small coefficients can round to zero according to the caller's floating-point
and denormal environment. There is no hidden denormal cleanup, allocation,
exception, I/O, lock, history, reset, lookahead or audio queue. The operation is
suited to the caller's model-update boundary; it does not consume audio ticks
or establish transformed-response latency.

[`examples/cpp_lpc_conditioning.cpp`](../../examples/cpp_lpc_conditioning.cpp)
shows a conjugate-pole model and an explicit scale:

```sh
c++ -std=c++17 -O2 -fno-fast-math -ffp-contract=off \
  -I "$(python -c 'from dsp_lab.cpp import get_include; print(get_include())')" \
  examples/cpp_lpc_conditioning.cpp -o /tmp/dsp-lab-lpc-conditioning-example
/tmp/dsp-lab-lpc-conditioning-example
python -m unittest discover -s tests -p test_runtime_lpc_conditioning.py -v
```

The optional root CMake example target is `dsp-lab-lpc-conditioning-example`;
the installed example target is `cpp-lpc-conditioning`. The wheel, sdist and
CMake installation contain the header without extra dependencies.

Tests independently factor known conjugate-pole polynomials and evaluate their
complex transfer denominators, compare 80-digit Decimal powers under two
contraction policies, and check scale-one exactness, in-place use, maximum
order, malformed inputs, underflow, large finite coefficients, unchanged fit
metadata and allocation hooks with a positive control. These are mathematical
and API checks, not consumer audio or performance qualification.
