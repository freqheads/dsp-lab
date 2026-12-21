"""Target-independent pitch measurements; experiment acceptance stays with callers."""
import math
import operator


def yin_f0(audio, sample_rate, *, fmin, fmax, threshold=0.15,
           rms_floor=1e-6, start_frame=0, stop_frame=None, channel=0):
    """Estimate stationary fundamental frequency using full-rate YIN.

    ``audio`` is a finite real mono ``(frames,)`` or ``(frames, channels)``
    array. Frequencies and ``sample_rate`` are Hz, region bounds are integer
    frame indices, and ``rms_floor`` is a nonnegative linear sample amplitude.
    The selected region must contain at least ``2*(floor(sample_rate/fmin)+1)``
    frames. Only the selected channel is analyzed; no channels are mixed.

    Search every integer lag from ``ceil(sample_rate/fmax)`` through
    ``floor(sample_rate/fmin)``. Each squared-difference sum uses the SAME
    ``N-max_lag-1`` source frames. Cumulative mean normalization starts at lag
    one, including lags below the search minimum. Pick the first descending
    local minimum strictly below ``threshold``, then refine its period by a
    quadratic displacement bounded to +/-0.5 sample and the supplied Hz range.
    There is no expected/target pitch, resampling, amplitude normalization,
    window, frame omission, or previous-pitch state. To avoid cancellation from
    DC, evaluate the translation-invariant difference on ``x-x[0]``. This
    deterministic numerical conditioning leaves the input and raw RMS unchanged.

    Return a detached, finite JSON-compatible dictionary. ``voiced`` means
    the input RMS meets its floor and a below-threshold minimum exists.
    ``frequency_hz`` and ``period_samples`` are None otherwise; ``reason`` is
    ``voiced``, ``below_rms_floor``, or ``no_threshold_minimum``. ``confidence``
    is one minus the selected integer-lag normalized difference, a periodicity
    measure, NOT a calibrated probability or an octave-certainty guarantee.
    ``candidates`` retains every below-threshold local minimum in increasing
    lag order, including subharmonic alternatives. ``lags_samples``,
    ``difference`` and ``normalized_difference`` retain the whole curve from
    zero through max_lag+1, including the right-neighbor analysis sample.
    ``analysis`` records region, settings, channel, and fixed comparison length.

    This is one stationary-region estimate, not a tracker or voicing classifier.
    Strong harmonics, missing fundamentals, modulation, noise and out-of-band
    input can produce octave errors or plausible in-band period multiples.
    Consumers must retain alternatives and define their own confidence and
    functional acceptance rules. The function neither mutates nor owns audio,
    writes files, loads plugins, nor opens a workspace. Requires NumPy.
    Invalid shape/region/settings, nonfinite/complex data, insufficient frames,
    or energy outside float64's finite range raise ValueError.
    """
    import numpy as np

    def integer(value, name):
        try:
            if isinstance(value, (bool, np.bool_)):
                raise TypeError
            return operator.index(value)
        except TypeError as error:
            raise ValueError(name + ' must be an integer') from error

    def finite(value, name):
        try:
            result = float(value)
        except (TypeError, ValueError, OverflowError) as error:
            raise ValueError(name + ' must be finite') from error
        if not math.isfinite(result):
            raise ValueError(name + ' must be finite')
        return result

    rate = finite(sample_rate, 'sample_rate')
    lo, hi = finite(fmin, 'fmin'), finite(fmax, 'fmax')
    cutoff, floor = finite(threshold, 'threshold'), finite(rms_floor, 'rms_floor')
    if rate <= 0 or not 0 < lo < hi <= rate/2:
        raise ValueError('Require 0 < fmin < fmax <= sample_rate/2')
    if not 0 < cutoff < 1 or floor < 0:
        raise ValueError('Require 0 < threshold < 1 and rms_floor >= 0')
    try:
        source = np.asarray(audio)
        if np.iscomplexobj(source):
            raise ValueError('Complex audio is unsupported')
        source = np.asarray(source, dtype=np.float64)
    except (TypeError, ValueError, OverflowError) as error:
        raise ValueError('Expected finite real audio') from error
    if source.ndim not in (1, 2) or not source.shape[0]:
        raise ValueError('Expected nonempty mono or (frames, channels) audio')
    channels = 1 if source.ndim == 1 else source.shape[1]
    selected_channel = integer(channel, 'channel')
    if not 0 <= selected_channel < channels or not np.isfinite(source).all():
        raise ValueError('Invalid channel or nonfinite audio')
    start = integer(start_frame, 'start_frame')
    stop = source.shape[0] if stop_frame is None else integer(stop_frame, 'stop_frame')
    if not 0 <= start < stop <= source.shape[0]:
        raise ValueError('Require 0 <= start_frame < stop_frame <= frames')
    samples = (source[start:stop] if source.ndim == 1
               else source[start:stop, selected_channel])
    min_period, max_period = rate/hi, rate/lo
    if (not math.isfinite(max_period) or not math.isfinite(min_period)
            or max_period > len(samples)/2-1):
        raise ValueError('Insufficient frames for this Hz range')
    min_lag, max_lag = math.ceil(min_period), math.floor(max_period)
    if max_lag < min_lag or len(samples) < 2*(max_lag+1):
        raise ValueError('Insufficient frames or integer lags for this Hz range')
    comparison_frames = len(samples)-max_lag-1
    # FFT correlation gives sum(x[j]*x[j+tau]) at every tau with the same j
    # interval. Fixed-length energy terms avoid overlap-length bias at long lags.
    try:
        with np.errstate(over='raise', invalid='raise', divide='raise'):
            signal_rms = float(np.sqrt(np.mean(samples*samples)))
            # d(tau) is invariant to any constant offset. Removing the first
            # selected sample ONLY inside this difference computation avoids
            # subtracting near-equal huge DC energies and inventing periodicity.
            conditioned = samples-samples[0]
            squared = conditioned*conditioned
            energy = np.concatenate(([0.], np.cumsum(squared)))
            nfft = 1 << (len(samples)+comparison_frames-2).bit_length()
            correlation = np.fft.irfft(
                np.fft.rfft(conditioned, nfft)*
                np.fft.rfft(conditioned[:comparison_frames][::-1], nfft), nfft)
            lags = np.arange(max_lag+2)
            difference = (energy[comparison_frames] +
                          energy[comparison_frames+lags]-energy[lags] -
                          2*correlation[comparison_frames-1+lags])
            # Nonnegative squared differences can be slightly negative from
            # FFT/summation roundoff at exact periods; their analytical floor is 0.
            difference = np.maximum(difference, 0.)
            difference[0] = 0.
            cumulative = np.cumsum(difference[1:])
            normalized = np.ones(max_lag+2)
            np.divide(difference[1:]*lags[1:], cumulative,
                      out=normalized[1:], where=cumulative > 0)
    except FloatingPointError as error:
        raise ValueError('Audio energy exceeds finite float64 analysis range') from error
    if not (np.isfinite(difference).all() and np.isfinite(normalized).all()):
        raise ValueError('Audio energy exceeds finite float64 analysis range')

    candidates = []
    for lag in range(min_lag, max_lag+1):
        center = normalized[lag]
        if (center < cutoff and center < normalized[lag-1]
                and center <= normalized[lag+1]):
            left, right = normalized[lag-1], normalized[lag+1]
            curvature = left-2*center+right
            displacement = 0.5*(left-right)/curvature if curvature > 0 else 0.
            period = float(np.clip(lag+np.clip(displacement, -.5, .5), rate/hi, rate/lo))
            candidates.append({'lag_samples': lag, 'period_samples': period,
                               'frequency_hz': float(rate/period),
                               'normalized_difference': float(center),
                               'confidence': float(np.clip(1-center, 0, 1))})
    voiced = signal_rms >= floor and bool(candidates)
    selected = candidates[0] if voiced else None
    return {
        'voiced': bool(voiced),
        'reason': ('voiced' if voiced else 'below_rms_floor'
                   if signal_rms < floor else 'no_threshold_minimum'),
        'frequency_hz': None if selected is None else selected['frequency_hz'],
        'period_samples': None if selected is None else selected['period_samples'],
        'confidence': None if selected is None else selected['confidence'],
        'rms': signal_rms, 'candidates': candidates,
        'lags_samples': lags.tolist(), 'difference': difference.tolist(),
        'normalized_difference': normalized.tolist(),
        'analysis': {'sample_rate': rate, 'fmin': lo, 'fmax': hi,
                     'threshold': cutoff, 'rms_floor': floor, 'channel': selected_channel,
                     'start_frame': start, 'stop_frame': stop,
                     'min_lag_samples': min_lag, 'max_lag_samples': max_lag,
                     'comparison_frames': comparison_frames,
                     'interpolation_max_samples': .5,
                     'difference_policy': 'fixed comparison length; full-rate FFT correlation',
                     'difference_conditioning': 'subtract first selected sample for constant-offset-invariant arithmetic; raw RMS/input unchanged',
                     'normalization': 'cumulative mean squared difference; no audio normalization'},
    }
