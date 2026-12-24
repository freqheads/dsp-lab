"""Absolute spectral power measurements; NumPy is imported only when called."""
import math
import numbers


def band_power_dbfs(audio, sample_rate, bands, *, nfft, hop, window='hann',
                    floor_dbfs=-300.0):
    """Measure window-weighted RMS power in explicit frequency bands.

    ``audio`` is finite real (samples, channels), with 1.0 the full-scale sample
    amplitude; values above full scale are permitted. ``sample_rate`` and each
    ``(low, high)`` pair in ``bands`` are Hz. Bands must be nonempty, ordered,
    nonoverlapping and within [0, sample_rate/2]; gaps are allowed. Bands are
    half-open [low, high), except the final band includes Nyquist if its high
    edge is exactly sample_rate/2. Frequencies refer to FFT-bin centers: there
    is no fractional-bin allocation. A band containing no bins has zero power.

    ``nfft`` (>=2) and ``hop`` (>=1) are integer samples; hop may exceed nfft.
    Frames start at 0, hop, 2*hop, ... . Only complete nfft-sample frames are
    retained, including for short/empty input. There is no centering, boundary
    extension, zero padding, detrending, resampling or file-peak normalization.
    ``window`` is 'hann' (periodic Hann, default), 'boxcar', or an explicit finite
    real nfft-element vector with positive finite squared sum. The window is
    used at its supplied scale; its scale cancels in the normalization.

    For X = rfft(frame*window), each bin's linear power is
    weight*abs(X)**2 / (nfft*sum(window**2)). Weights are 1 for DC and the
    even-nfft Nyquist bin, and 2 otherwise (including the last odd-nfft bin).
    Summing all bins equals sum((frame*window)**2)/sum(window**2), independently
    per channel. This is window-weighted RMS power, not coherent peak amplitude
    or a PSD. 0 dBFS means RMS 1.0; a unit-peak coherent sine away from DC and
    Nyquist measures -3.0102999566 dBFS when its complete main lobe is included.

    Return a dictionary of NumPy arrays: ``power``, ``levels_dbfs``,
    ``zero_power`` and ``floored`` all have (frame, band, channel) layout.
    ``power`` is unfloored Float64 linear power; levels are
    10*log10(max(power, 10**(floor_dbfs/10))). ``zero_power`` marks computed
    power == 0 (including possible floating-point underflow); ``floored`` marks
    power strictly below the floor. Floor equality is not flagged. Frame
    ``frame_start_samples``/``frame_stop_samples`` describe half-open support;
    ``frame_center_samples``/``frame_center_seconds`` use its midpoint
    start+(nfft-1)/2, including half samples. ``metadata`` is JSON-compatible
    normalization, window, bin-count, boundary, channel and floor provenance.
    No stereo/channel aggregate or acceptance verdict is inferred. Inputs are
    not modified; output arrays are owned by the caller. NumPy is required only
    at call time. Invalid shapes/parameters, nonfinite samples or arithmetic
    overflow raise ValueError. An unrepresentable linear floor is rejected.
    """
    import numpy as np

    def real_scalar(value, label):
        if isinstance(value, (bool, np.bool_)) or not isinstance(value, numbers.Real):
            raise ValueError(label + ' must be a finite real scalar')
        try:
            converted = float(value)
        except (ValueError, OverflowError) as error:
            raise ValueError(label + ' must be a finite real scalar') from error
        if not math.isfinite(converted):
            raise ValueError(label + ' must be a finite real scalar')
        return converted

    def real_array(value, label):
        try:
            array = np.asarray(value)
            if (not np.issubdtype(array.dtype, np.number) or np.iscomplexobj(array)
                    or np.issubdtype(array.dtype, np.bool_)):
                raise ValueError(label + ' must contain real numbers')
            with np.errstate(over='ignore', invalid='ignore'):
                array = array.astype(np.float64)
        except (TypeError, ValueError, OverflowError) as error:
            raise ValueError(label + ' must contain finite real numbers') from error
        if not np.isfinite(array).all():
            raise ValueError(label + ' must contain finite real numbers')
        return array

    rate = real_scalar(sample_rate, 'sample_rate')
    if rate <= 0:
        raise ValueError('sample_rate must be positive')
    for value, minimum, label in ((nfft, 2, 'nfft'), (hop, 1, 'hop')):
        if (isinstance(value, (bool, np.bool_)) or not isinstance(value, numbers.Integral)
                or value < minimum):
            raise ValueError(label + ' must be an integer >= ' + str(minimum))
    nfft, hop = int(nfft), int(hop)
    floor_dbfs = real_scalar(floor_dbfs, 'floor_dbfs')
    try:
        floor_power = 10.0 ** (floor_dbfs / 10.0)
    except OverflowError as error:
        raise ValueError('floor_dbfs must produce positive finite Float64 power') from error
    if not math.isfinite(floor_power) or floor_power <= 0:
        raise ValueError('floor_dbfs must produce positive finite Float64 power')

    values = real_array(audio, 'audio')
    if values.ndim != 2 or values.shape[1] < 1:
        raise ValueError('audio must have (samples, channels) shape with >=1 channel')
    intervals = real_array(bands, 'bands')
    nyquist = rate / 2.0
    if (intervals.ndim != 2 or intervals.shape[0] < 1 or intervals.shape[1] != 2
            or np.any(intervals[:, 0] < 0) or np.any(intervals[:, 1] > nyquist)
            or np.any(intervals[:, 0] >= intervals[:, 1])
            or np.any(intervals[1:, 0] < intervals[:-1, 1])):
        raise ValueError('bands must be ordered nonoverlapping (low, high) Hz pairs within Nyquist')

    if isinstance(window, str):
        if window == 'hann':
            weights = 0.5 - 0.5 * np.cos(2.0 * np.pi * np.arange(nfft) / nfft)
            window_metadata = {'name': 'hann', 'periodic': True,
                               'formula': '0.5 - 0.5*cos(2*pi*n/nfft), n=0..nfft-1'}
        elif window == 'boxcar':
            weights = np.ones(nfft, dtype=np.float64)
            window_metadata = {'name': 'boxcar'}
        else:
            raise ValueError("window must be 'hann', 'boxcar', or a real nfft-element vector")
    else:
        weights = real_array(window, 'window')
        if weights.ndim != 1 or len(weights) != nfft:
            raise ValueError('window must be a real nfft-element vector')
        window_metadata = {'name': 'custom', 'values': weights.tolist()}
    with np.errstate(over='ignore', invalid='ignore'):
        squared_sum = float(np.sum(weights * weights))
        denominator = nfft * squared_sum
    if squared_sum <= 0 or not math.isfinite(denominator) or denominator <= 0:
        raise ValueError('window must have positive finite squared sum and normalization')

    bin_width = rate / nfft
    if bin_width <= 0:
        raise ValueError('sample_rate/nfft must be positive at Float64 precision')
    frequencies = np.arange(nfft//2 + 1, dtype=np.float64) * bin_width
    if nfft % 2 == 0:
        frequencies[-1] = nyquist
    one_sided = np.full(len(frequencies), 2.0)
    one_sided[0] = 1.0
    if nfft % 2 == 0:
        one_sided[-1] = 1.0
    includes_nyquist = bool(intervals[-1, 1] == nyquist)
    selections = []
    for index, (low, high) in enumerate(intervals):
        selected = (frequencies >= low) & (frequencies < high)
        if index == len(intervals) - 1 and includes_nyquist and nfft % 2 == 0:
            selected[-1] = True
        selections.append(selected)

    count = max(0, 1 + (len(values) - nfft) // hop)
    starts = np.arange(count, dtype=np.int64) * hop
    stops = starts + nfft
    centers = starts.astype(np.float64) + (nfft - 1) / 2.0
    with np.errstate(over='ignore', invalid='ignore'):
        center_seconds = centers / rate
    if not np.isfinite(center_seconds).all():
        raise ValueError('Frame timestamps overflow; sample_rate is too small')
    power = np.empty((count, len(intervals), values.shape[1]), dtype=np.float64)
    for frame_index, start in enumerate(starts):
        with np.errstate(over='ignore', invalid='ignore', under='ignore'):
            spectrum = np.fft.rfft(values[start:start+nfft] * weights[:, None], axis=0)
            bin_power = (spectrum.real**2 + spectrum.imag**2) * one_sided[:, None] / denominator
            for band_index, selected in enumerate(selections):
                power[frame_index, band_index] = np.sum(bin_power[selected], axis=0)
        if not np.isfinite(bin_power).all() or not np.isfinite(power[frame_index]).all():
            raise ValueError('Spectral power overflow; scale samples/window explicitly')
    floored = power < floor_power
    levels = 10.0 * np.log10(np.maximum(power, floor_power))
    return {
        'power': power,
        'levels_dbfs': levels,
        'zero_power': power == 0,
        'floored': floored,
        'frame_start_samples': starts,
        'frame_stop_samples': stops,
        'frame_center_samples': centers,
        'frame_center_seconds': center_seconds,
        'metadata': {
            'schema': 'dsp-lab-band-power-dbfs-v1',
            'sample_rate_hz': rate,
            'input_layout': ['sample', 'channel'],
            'output_layout': ['frame', 'band', 'channel'],
            'channels': values.shape[1],
            'channel_policy': 'independent; no aggregate',
            'input_samples': len(values),
            'frame_count': count,
            'nfft_samples': nfft,
            'hop_samples': hop,
            'window': window_metadata,
            'window_squared_sum': squared_sum,
            'normalization_denominator': denominator,
            'normalization': 'one-sided abs(rfft(frame*window))**2 / (nfft*sum(window**2))',
            'one_sided_weights': 'DC=1; even-nfft Nyquist=1; all other bins=2',
            'power_units': 'window-weighted full-scale RMS squared',
            'level_units': 'dBFS; 0 dBFS = RMS 1.0',
            'full_scale_sample_amplitude': 1.0,
            'file_peak_normalization': False,
            'detrend': False,
            'arithmetic': 'Float64 samples, window, FFT and power',
            'boundary': 'drop incomplete frames; no extension or centering',
            'padding': 'none',
            'trailing_unframed_samples': len(values) - int(stops[-1]) if count else len(values),
            'gap_samples_between_frames': max(0, hop - nfft),
            'frame_support': '[start, stop) samples',
            'frame_center': 'support midpoint: start + (nfft-1)/2',
            'bands_hz': intervals.tolist(),
            'band_edges': '[low, high); final high=Nyquist includes Nyquist',
            'bin_allocation': 'whole bins by center frequency; no fractional bins',
            'band_bin_counts': [int(np.count_nonzero(selected)) for selected in selections],
            'nyquist_hz': nyquist,
            'nyquist_bin_present': nfft % 2 == 0,
            'final_band_includes_nyquist': includes_nyquist,
            'floor_dbfs': floor_dbfs,
            'floor_power': floor_power,
            'zero_power_policy': 'computed Float64 power == 0; may include underflow',
            'floored_policy': 'computed power < floor_power; equality not flagged',
        },
    }
