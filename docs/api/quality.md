# Explicit-support residual quality measurements

`dsp_lab.quality.windowed_residual_metrics(reference, candidate, *, supports,
normalization_floor, level_floor)` measures equal finite real numeric arrays
with shape `(frames, channels)`. NumPy is needed when calling the function;
importing the module keeps NumPy optional. This helper does not depend on SciPy.

The caller declares every integer `[start, stop)` support and both positive
finite linear-amplitude floors. Supports are nonempty, may overlap or repeat,
and retain their exact order. NumPy integer bounds work; boolean bounds, float
bounds, empty/reversed/out-of-range supports, complex/nonfinite/nonnumeric data,
zero channels or zero frames raise `ValueError`. Channels are measured
independently in recording order. Inputs are unchanged and reports own no audio.

```python
import json
import numpy as np
from dsp_lab.quality import windowed_residual_metrics

reference = np.zeros((961, 2), dtype=np.float32)
candidate = reference.copy()
candidate[480, 1] = .02
report = windowed_residual_metrics(reference, candidate,
    supports=[(0, 961), (0, 480), (480, 960), (960, 961)],
    normalization_floor=1e-4, level_floor=1e-12)
assert report['supports'][2]['channels'][1]['max_abs_error_frame'] == 480
json.dumps(report, allow_nan=False)
```

Both input arrays convert separately to float64 **before subtraction**.
The residual is `candidate-reference`, without fitting gain, timing, phase or
polarity, changing level, limiting, filtering or resampling. The implementation
uses float64 peak-scaled means and RMS accumulation to avoid overflow from
squaring large finite samples and underflow from squaring very quiet samples.
This can differ by a few float64 rounding units from an unscaled sum of squares.
Unrepresentable residuals, edge differences or normalized ratios raise
`ValueError`. Successful reports contain only finite JSON scalars, lists/dicts,
and `None` where a support has no adjacent edge.

The top-level dict records metric version, arithmetic, frame/channel counts,
floors and adjacency policy. Each `supports` entry records the exact
`start_frame`, `stop_frame`, `frames`, edge bounds/count and `channels`.
Each channel dict contains:

| Field | Definition |
| --- | --- |
| `reference_rms_fs`, `candidate_rms_fs`, `residual_rms_fs` | Raw linear RMS on exactly the declared sample support |
| `normalization_denominator_fs`, `nrms` | `max(reference_rms_fs, normalization_floor)` and residual RMS divided by it |
| `max_abs_error_fs`, `max_abs_error_frame` | Largest absolute residual and first absolute recording frame attaining it |
| `reference_dc_fs`, `candidate_dc_fs`, `residual_dc_fs` | Signed means of the two raw signals and residual |
| `reference_peak_fs`, `candidate_peak_fs`, `peak_increase_fs` | Raw absolute peaks and candidate peak minus reference peak |
| `reference_level_dbfs`, `candidate_level_dbfs`, `level_delta_db` | `20*log10(max(raw_RMS, level_floor))` and candidate minus reference level |
| `reference_over_1fs_count`, `candidate_over_1fs_count` | Count of raw samples with absolute value strictly greater than 1 FS |
| `adjacent_residual_rms_fs` | RMS of the residual's adjacent differences, using the ownership rule below |
| `max_adjacent_residual_difference_fs`, `max_adjacent_residual_difference_frame` | Largest absolute adjacent residual difference and its first right-hand recording frame |

An all-zero residual still has a sample maximum witness at `start_frame`.
This is the earliest frame attaining the zero maximum, rather than a failure.
The helper has no near-full-scale count: the consumer can count samples using
its own explicitly chosen near-full-scale level.

Adjacent differences have **right-frame ownership**. A support `[start, stop)`
owns `e[k]-e[k-1]` for integer `k` in `[max(start, 1), stop)`. Thus `[480, 960)`
includes the edge from frame 479 to frame 480; otherwise partitioning a recording
into 10 ms windows could hide every boundary edge. The `adjacent_start_frame`
and `adjacent_stop_frame` record those right-frame bounds;
`adjacent_predecessor_frame` records their first left sample. That predecessor
is outside the ordinary sample support when `start > 0`, and is an explicit
dependency rather than a hidden expansion of the sample RMS/peak support.
A support containing only recording frame zero has `adjacent_frames=0`, zero
edge RMS/maximum, and a `None` maximum frame and predecessor. Nonzero-start
single-frame supports own one edge.

The slope is the difference of the **residual**, not a raw signal derivative.
Identical signals with large raw adjacent jumps therefore have zero residual
slope. First-worst witnesses use exact numerical maximum equality and choose
the earliest frame within that support, without a tolerance or tie fitting.

The caller supplies whole-case supports if it wants whole-case metrics, and
constructs all local supports and activity masks from its own frozen policy.
No pass/fail, sample rate, active-window selection, envelope threshold, listening
claim, spectral verdict or stereo-pooling policy is embedded in this API.
Compose `dsp_lab.metrics.band_energy_db` separately for consumer spectral
policies; this helper does not claim a spectral gate.

Working storage is O(frames*channels + largest_support*channels), plus detached
scalar reports proportional to supports*channels. There is no state, reset,
file I/O, host/device interaction, installed-environment mutation or processing
latency. The proposal's synthetic tests cover identity, analytic +/-0.2 dB
gain, one-sample delay, isolated 0.02 FS error, stereo isolation, 10 ms boundary
edges, float32-before-subtraction, a scalar oracle, quiet/large values, malformed
inputs/supports/floors, detached reports and import without optional packages.
