# Absolute band power

`dsp_lab.spectral.band_power_dbfs` measures window-weighted RMS power separately
for every frame, band and channel. It is also available as
`dsp_lab.metrics.band_power_dbfs`. Importing `dsp_lab.spectral` needs only the
standard library; calling it needs the `analysis` extra (NumPy).

```python
import numpy as np
from dsp_lab.signals import time_axis, tone
from dsp_lab.spectral import band_power_dbfs

rate, nfft = 48000, 4096
frequency = 193 * rate / nfft
audio = tone(time_axis(rate, 2*nfft), frequency, .5)[:, None]
result = band_power_dbfs(audio, rate, [(0, 1000), (1000, 4000), (4000, rate/2)],
                         nfft=nfft, hop=1024)
assert result['levels_dbfs'].shape == (5, 3, 1)  # frame, band, channel
np.testing.assert_allclose(result['levels_dbfs'][:, 1, 0],
                           20*np.log10(.5/np.sqrt(2)), atol=1e-12)
assert result['metadata']['padding'] == 'none'
```

The reference is RMS 1.0 = 0 dBFS. A unit-peak coherent sinusoid away from
DC/Nyquist is -3.0102999566 dBFS when its complete main lobe is included. Values
above full scale are allowed and can produce positive levels. There is no
file-peak normalization, stereo mixing, DC removal, fitted gain or resampling.
This metric is not a power spectral density or a peak-amplitude estimate.

## Input and frame contract

- `audio` is a finite real numeric array shaped `(samples, channels)`, with at
  least one channel. Samples are full-scale amplitude ratios, where 1.0 is the
  full-scale sample value. Integer values are interpreted at their supplied
  scale, rather than automatically divided by a PCM range.
- `sample_rate` is a positive finite rate in Hz. `nfft >= 2` and `hop >= 1`
  are integer samples; hop can exceed nfft, leaving declared gaps.
- `bands` is a nonempty ordered list of nonoverlapping `(low, high)` Hz pairs
  within `[0, sample_rate/2]`. Gaps and bands containing no bins are allowed.
  Bins are assigned by center frequency to half-open intervals `[low, high)`.
  Only the final band includes its high endpoint when it equals Nyquist.
  An even transform then includes its Nyquist bin; an odd transform has none.
  There is no fractional-bin allocation or automatic band expansion.
- `window='hann'` uses the periodic sequence
  `0.5 - 0.5*cos(2*pi*n/nfft)`, `n=0..nfft-1`. `'boxcar'` uses ones.
  An explicit real finite nfft-element window is also accepted, with positive
  finite squared sum and normalization denominator. Signed coefficients are
  allowed. Custom coefficients are retained in metadata.
- Frame starts are `0, hop, 2*hop, ...`. Only complete nfft-sample frames are
  used; incomplete trailing samples are dropped. There is no boundary extension,
  centering or zero padding. Short or empty input returns zero frames. To study
  a different boundary policy, prepare that input explicitly and record it.

For a frame `x` and window `w`, the bin power is

```text
X[k] = rfft(x * w)[k]
P[k] = weight[k] * abs(X[k])**2 / (nfft * sum(w**2))
weight[DC] = 1
weight[Nyquist] = 1 only for even nfft
weight[all other bins] = 2
```

By Parseval, the sum of all bin powers equals `sum((x*w)**2)/sum(w**2)`.
That equality is per frame and channel; it is the window-weighted RMS squared,
not necessarily an unweighted finite-frame mean square. The highest positive
bin of an odd FFT must be doubled. Normalizing by the window's squared sum
also makes the result invariant to a finite representable window scale.

## Output, floors and region selection

The returned dictionary owns these NumPy arrays:

| Key | Layout / meaning |
| --- | --- |
| `power` | Float64 `(frame, band, channel)`, linear power before flooring |
| `levels_dbfs` | Same layout, `10*log10(max(power, floor_power))` |
| `zero_power` | Same layout, computed Float64 power equals zero |
| `floored` | Same layout, power strictly below `floor_power` |
| `frame_start_samples`, `frame_stop_samples` | Half-open support `[start, stop)` |
| `frame_center_samples`, `frame_center_seconds` | Support midpoint `start+(nfft-1)/2`, possibly a half sample |
| `metadata` | JSON-compatible normalization, window, bin counts, rate, channels, boundary, padding and floor provenance |

`floor_dbfs=-300.0` is the default. `floor_power = 10**(floor_dbfs/10)` must be
finite and strictly positive in Float64. Raw power is never replaced by the
floor. Zero flags include computed underflow; they are not proof of mathematical
silence. A value exactly equal to the floor is not flagged as floored. Empty
bands produce zero power and both flags. Empty-frame outputs keep their band
and channel dimensions. The metadata records trailing unframed samples and
gaps for hop greater than nfft.

For an experiment that admits only baseline bands above -80 dBFS, compute the
mask from baseline `levels_dbfs > -80` using a floor below -80 dBFS. Preserve
zero/floor/excluded values in its report. Do not substitute a relative file
peak or average stereo first. Experiment-specific thresholds, eligible regions
and acceptance remain with the consumer. To admit only frames fully inside
`[begin, end)`, require `frame_start_samples >= begin` and
`frame_stop_samples <= end`; selecting solely by the center admits partial
support across boundaries.

Invalid shapes, nonnumeric/complex/nonfinite inputs, Boolean scalar controls,
invalid bands/windows/hops, unrepresentable floors and arithmetic/timestamp
overflow raise `ValueError`. Samples, windows and band inputs are not modified.
The function allocates Float64 analysis/output buffers; it is an offline metric,
not a real-time processing API. Return arrays need explicit encoding if written
to JSON; the metadata can be written directly with `allow_nan=False`.

## Compatibility

`metrics.band_energy_db` remains unchanged. It uses its historical SciPy STFT
scale and defaults, including boundary behavior. Its values are not relabeled
as absolute dBFS, and archived measurements are not converted or replaced.
For a steady unit-peak coherent tone, the old scale can read -4.2596873227
while this API reads -3.0102999566 dBFS. Different normalization and frame
support mean that a constant offset is not a general conversion rule.

The behavioral tests use synthetic arrays only: direct time-domain Parseval,
an independent signed-frequency DFT, DC, even Nyquist, odd FFTs, coherent tones,
noise, channel independence, zeros, level scaling, region support and invalid
inputs. They establish the normalization contract, not plugin fidelity,
listening acceptance, hardware behavior or CPU performance.
