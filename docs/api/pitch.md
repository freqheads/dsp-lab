# Stationary fundamental-frequency measurement

`dsp_lab.pitch.yin_f0` estimates one fundamental frequency from an explicitly
selected, stationary region. It searches the caller's full frequency range and
has no target frequency, tracking history, plugin dependency, or fitting to an
expected note. Install the `analysis` extra; NumPy is loaded only when called.

```python
from dsp_lab.pitch import yin_f0
from dsp_lab.signals import time_axis, tone

time = time_axis(48000, 48000)
audio = tone(time, 187.5, amplitude=.1)
result = yin_f0(audio, 48000, fmin=30, fmax=2200,
                threshold=.15, rms_floor=1e-6,
                start_frame=0, stop_frame=48000, channel=0)
assert result['voiced']
assert abs(result['frequency_hz'] - 187.5) < .1
```

## Inputs and ownership

Audio is real mono `(frames,)` or `(frames, channels)`. `channel` selects one
channel; there is no channel mixing. Sample rate and frequency bounds are Hz,
region bounds are integer frame indices, and the RMS floor is a linear sample
amplitude. The selected region must contain at least
`2*(floor(sample_rate/fmin)+1)` frames. Invalid/nonfinite settings, complex or
nonfinite audio, empty/malformed shapes, invalid regions/channels, insufficient
duration, and float64 energy overflow raise `ValueError`.

The function reads without mutating its input and returns detached Python
scalars/lists, ready for finite JSON. It owns no files, processes, plugin
instances or temporary directories. Keep those with existing DSP Lab capture,
host, provenance and workspace APIs.

## Exact measurement policy

For `N` selected samples and `tau_max=floor(sample_rate/fmin)`, use the same
`W=N-tau_max-1` comparison samples at every lag:

```text
d(tau) = sum(j=0..W-1, (x[j]-x[j+tau])^2)
CMND(0) = 1
CMND(tau) = tau*d(tau)/sum(k=1..tau, d(k))
```

When the denominator is zero, CMND is one. Difference sums are computed with
full-rate FFT correlation and fixed-length energy sums. The difference is
constant-offset invariant; its arithmetic uses `x-x[0]` to avoid cancellation
between near-equal DC energies. This deterministic conditioning neither mutates
input audio nor changes its reported raw RMS. No resampling, window, audio
normalization, or target-constrained lag range occurs.
Negative squared-difference roundoff is clamped to its analytical zero floor.

Search integer lags `ceil(sample_rate/fmax)..floor(sample_rate/fmin)`. A candidate
is strictly below `threshold`, lower than its left neighbor, and no higher than
its right neighbor. Select the first candidate in increasing lag order, then
refine with the neighboring CMND parabola, bounded to ±0.5 sample and the explicit
frequency limits. Cumulative normalization includes lags below the search's
minimum; these cannot silently be omitted.

## Result contract

| Field | Meaning |
| --- | --- |
| `voiced` | RMS meets its floor and a below-threshold local minimum exists |
| `reason` | `voiced`, `below_rms_floor`, or `no_threshold_minimum` |
| `frequency_hz`, `period_samples` | Selected refined frequency/period, or `None` |
| `rms` | RMS of the entire selected channel region, linear amplitude |
| `confidence` | One minus the selected integer-lag CMND, or `None` |
| `candidates` | Every below-threshold minimum, increasing lag, including subharmonic alternatives |
| `lags_samples` | Full lag grid from zero through `tau_max+1` |
| `difference` | Raw fixed-length squared-difference sums on that grid |
| `normalized_difference` | Full CMND curve on the same grid |
| `analysis` | Rate/bounds/floor/threshold, channel/region, comparison length and numeric policy |

Each candidate records its integer `lag_samples`, refined `period_samples` and
`frequency_hz`, integer-lag `normalized_difference`, and `confidence`. Candidates
remain visible even when input RMS is below its floor; they cannot make that
input voiced. Curves retain the extra right neighbor used by interpolation.

## Interpretation and limits

Confidence measures periodicity, not a calibrated probability or evidence of
octave certainty. This stationary estimator can prefer a strong second harmonic
when a fundamental is weak. Every alternative remains visible rather than being
silently corrected toward an expected pitch. Missing fundamentals, out-of-band
frequencies, noise, transients and modulation can produce plausible period
multiples or no estimate. Constant/silent input has no pitch claim. A returned
frequency does not prove monophony, voicing, sonic identity, pitch independence,
or reference fidelity.

Consumers own stationarity windows, bounds and thresholds, treatment of
alternatives/ambiguity, and test acceptance. Preserve the curves and raw input
identity when reporting results. No previous measurement API is changed.
