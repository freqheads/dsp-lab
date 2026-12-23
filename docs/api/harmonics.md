# Complex harmonic measurements

`dsp_lab.metrics.harmonic_components(audio, frequency, sample_rate, *,
start_frame=0, stop_frame=None, max_harmonics=10, channel=0)` projects a selected
finite real `(frames, channels)` array onto exact positive harmonics. Frequencies
are Hz and bounds are integer frame indices. Components are complex peak
amplitudes, ordered H1 upward, with harmonics at/above Nyquist omitted.

```python
from dsp_lab.metrics import harmonic_components
components = harmonic_components(audio, 250, 48000,
    start_frame=48000, stop_frame=96000, max_harmonics=8)
encoded = [[float(c.real), float(c.imag)] for c in components]
```

The rectangular-window phase origin is recording frame zero, including when the
selected region starts later. Choose coherent steady regions explicitly; leakage,
nonstationarity, and components near zero can invalidate phase interpretation.
No gain/time fit, resampling, window selection or DC subtraction is inferred.
JSON consumers explicitly encode real/imaginary parts. Malformed regions,
channels or nonfinite audio raise ValueError. NumPy is required.

`harmonic_levels` remains unchanged: it uses a Hann window and returns magnitudes.
The two APIs have intentionally distinct window and phase contracts.

## Supplied phase trajectories for nonstationary sources

`harmonic_trajectory_projection(audio, phase_cycles, sample_rate, *,
harmonic_indices, start_frame=0, stop_frame=None, channel=0, window='hann')`
projects one audio channel onto a caller-supplied phase trajectory, including
continuous glides and vibrato. It returns the frozen typed
`HarmonicTrajectoryProjection` dataclass. The caller supplies finite real audio
with shape `(frames, channels)` and unwrapped fundamental phase with shape
`(frames,)`, in cycles at every audio sample center. The phase array covers the
whole input, even when selecting a later region; the API never resets phase at
the region start. Sample rate is Hz and the selected region is
`[start_frame, stop_frame)`, at least three frames.

```python
import numpy as np
from dsp_lab.metrics import harmonic_trajectory_projection

rate = 48000
t = np.arange(rate // 2) / rate
# Continuous phase with 8 Hz of frequency deviation at a 5 Hz vibrato rate.
phase_cycles = 300*t + 8/(2*np.pi*5)*np.sin(2*np.pi*5*t)
source = (.25*np.cos(2*np.pi*phase_cycles + .4))[:, None]
projection = harmonic_trajectory_projection(source, phase_cycles, rate,
    harmonic_indices=(1, 2, 3), start_frame=0, stop_frame=len(source),
    channel=0, window='hann')
print(projection.magnitudes, projection.image_leakage,
      projection.condition_number)
# JSON reports must encode complex sums/components/Gram as real/imaginary pairs.
encoded_components = [[c.real, c.imag] for c in projection.components]
```

The trajectory may come from a synthetic source definition or an independent
measurement. The analysis does not estimate or choose it. An expected-band
projection cannot determine whether a fundamental, octave, or harmonic family
was independently identified correctly: supplying half the phase and doubled
harmonic indices projects onto the same bands. Constant phase offsets rotate
complex coefficients without changing their magnitudes. A strong expected-band
projection is therefore not independent F0, tracking, voicing, sonic or latency
evidence. This API can qualify nonstationary source fixtures whose modulation
violates a stationary estimator's assumptions; consumers must retain separate
independent pitch and complete-renderer checks. It never sends an expected F0
to a renderer.

### Scaling and support

For supplied phase `phi`, selected samples `x`, window `w` and harmonic `h`, the
API uses float64/complex128 arithmetic:

```text
P_h = sum(w * x * exp(-2j*pi*h*phi))
C_h = 2*P_h / sum(w)
magnitude_h = abs(C_h)
power_h = abs(C_h)**2 / 2
```

`complex_sums` retains `P_h`; `components`, `magnitudes` and `powers` retain the
other three quantities in exactly the caller's harmonic order. Complex
components are peak-amplitude coefficients and powers are sinusoidal
mean-square proxies in squared sample units. Powers are not an additive
decomposition of total signal energy. No gain, polarity, phase or delay is
fitted; there is no DC subtraction, basis inversion or modification of audio.

The shared finite-region window policy is symmetric `numpy.hanning(N)` for
`'hann'` and all ones for `'rectangular'`. Hann has exactly the historical
`harmonic_levels` window and amplitude normalization. With stationary phase,
`20*log10(magnitudes)` agrees with that API to floating-point expression-order
roundoff; behavioral tests declare `1e-10` dB for their nonzero float64 cohort.
The existing `harmonic_levels` values and APIs are preserved. Rectangular
projection also agrees with `harmonic_components` when the supplied phase uses
that function's recording-frame-zero origin.

The result records the region/channel/window, `window_sum`,
`window_sum_squares`, `coherent_gain=sum(w)/N`,
`effective_frames=sum(w)**2/sum(w**2)`, and `component_scale=2/sum(w)`.
`phase_span_cycles` spans the selected first and last sample centers.
`step_frequency_range_hz` is the min/max adjacent phase difference times sample
rate, not a continuous-time frequency estimate. Every selected phase increment
must be positive and strictly below `0.5/max(harmonic_indices)` cycles/sample.
Out-of-range requested harmonics cause an error instead of silent omission.
This check cannot exclude between-sample modulation or prior aliasing.

### Conditioning and leakage limits

Finite support allows DC, other harmonics and a real signal's negative-frequency
images to contaminate the coefficients. The result reports a weighted Gram
matrix with signed harmonic order `(0, *harmonic_indices, *negative_indices)`:

```text
G[i,j] = sum(w * exp(2j*pi*(k_j-k_i)*phi)) / sum(w)
```

`basis_gram` retains this complete complex matrix, `image_leakage[h]` is
`abs(G[+h,-h])`, and `max_basis_leakage` is the largest off-diagonal magnitude,
including DC. For a source consisting only of DC `d` and the requested real
harmonic components `c_j`, its projected coefficient is
`C_h = 2*d*G[h,0] + sum(c_j*G[h,+j] + conj(c_j)*G[h,-j])`.
This identity permits explicit contamination bounds when those source component
magnitudes are known. For example, a single real sinusoid has a conjugate-image
amplitude-error bound `abs(c_h)*image_leakage[h]`. The diagnostics provide no
universal bound for arbitrary unmodeled signal content or a wrong trajectory.

`basis_rank` uses the singular-value cutoff
`(2*H+1)*float64_epsilon*largest_singular_value`. `condition_number` is the
Gram singular-value ratio, or `None` if numerically rank deficient. The Gram
condition number is the squared condition number of the corresponding weighted
basis. No inversion, leakage correction or conditioning acceptance threshold is
applied. Short regions with little phase advance may produce large leakage and
coefficients far from the true sinusoid amplitude; retain those diagnostics.

NumPy is loaded only when a metric is used. Results contain detached immutable
Python scalars/tuples, own no audio, and hold no reset or tracking state.
Malformed/complex/nonfinite input, invalid bounds/channel/window, duplicate or
nonpositive harmonic indices, nonadvancing/aliased phase and arithmetic overflow
raise `ValueError`. Working storage is `O(N*(2*H+1)+(2*H+1)**2)`; the caller owns
the region and harmonic-count resource policy. No files, host or plugin are
opened.
