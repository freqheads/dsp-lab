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
