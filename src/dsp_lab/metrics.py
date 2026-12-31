"""Generic scalar, alignment, harmonic and band-energy measurements."""
from dataclasses import dataclass
from typing import Optional, Sequence, Tuple


def _analysis_window(frames, name):
    """Shared finite-region window policy; Hann is symmetric, not periodic."""
    import numpy as np
    if name == 'hann':
        return np.hanning(frames)
    if name == 'rectangular':
        return np.ones(frames, dtype=np.float64)
    raise ValueError("window must be 'hann' or 'rectangular'")

from .spectral import band_power_dbfs


def rms(audio, *, dtype=None):
    """Measure linear RMS; dtype lets the caller explicitly choose accumulation precision."""
    import numpy as np
    values = np.asarray(audio, dtype=dtype)
    return float(np.sqrt(np.mean(values * values)))


def db(value, *, floor=1e-12):
    """Convert a linear amplitude ratio to dB, clamping to the supplied positive floor."""
    import numpy as np
    return float(20 * np.log10(max(float(value), floor)))


def aligned_by_correlation(reference, candidate, *, maxlag, channel=0):
    """Trim two (frames, channels) arrays using a measured correlation peak.

    maxlag bounds the search in samples; channel selects the timing reference.
    A negative returned lag means the candidate is later. This operation fits
    timing and is separate from waveform.compare(), whose default offset is zero.
    """
    import numpy as np
    from scipy import signal
    correlation = signal.correlate(reference[:, channel], candidate[:, channel], method='fft')
    lags = signal.correlation_lags(len(reference), len(candidate))
    valid = np.abs(lags) <= maxlag
    lag = int(lags[valid][np.argmax(correlation[valid])])
    reference = reference[max(lag, 0):]
    candidate = candidate[max(-lag, 0):]
    frames = min(len(reference), len(candidate))
    return reference[:frames], candidate[:frames], lag


def harmonic_levels(audio, frequency, sample_rate, *, start_frame=0, stop_frame=None,
                    max_harmonics=10, min_frames=0, channel=0):
    """Measure windowed harmonic amplitudes in dB for a caller-selected region.

    frequency/sample_rate are Hz; start_frame/stop_frame are sample indices.
    The channel, minimum region length, and harmonic count are caller policy.
    Harmonics at or above Nyquist are omitted; short regions return an empty list.
    """
    import numpy as np
    selected = audio[start_frame:stop_frame, channel]
    if len(selected) < max(3, min_frames):
        return []
    time = np.arange(len(selected)) / sample_rate
    window = _analysis_window(len(selected), 'hann')
    count = min(max_harmonics, int((sample_rate / 2 - 1) // frequency))
    levels = []
    for harmonic in range(1, count + 1):
        # Project onto each harmonic; compensate the Hann window's amplitude loss.
        projection = np.sum(selected * window * np.exp(-2j * np.pi * frequency * harmonic * time))
        amplitude = 2 * abs(projection) / window.sum()
        levels.append(db(amplitude))
    return levels


def band_energy_db(audio, sample_rate, edges, *, nperseg, noverlap, power_floor):
    """Measure channelwise, time-resolved STFT energy inside explicit frequency bands.

    audio is (frames, channels), edges are Hz, and nperseg/noverlap are samples.
    power_floor is a linear energy floor before 10*log10. The caller supplies
    every spectral-analysis setting instead of inheriting a plugin objective.
    """
    import numpy as np
    from scipy.signal import stft
    frequency, _, spectrum = stft(audio.T, fs=sample_rate, nperseg=nperseg,
                                  noverlap=noverlap, axis=-1)
    power = np.abs(spectrum) ** 2
    bands = []
    for low, high in zip(edges, edges[1:]):
        # Sum FFT-bin energy separately for each channel and time window.
        selected_bins = (frequency >= low) & (frequency < high)
        energy = power[:, selected_bins].sum(axis=1)
        bands.append(10 * np.log10(np.maximum(energy, power_floor)))
    return np.stack(bands)


def harmonic_components(audio, frequency, sample_rate, *, start_frame=0,
                        stop_frame=None, max_harmonics=10, channel=0):
    """Project a finite region onto exact harmonics with a rectangular window.

    Audio is (frames, channels), frequency/sample_rate are Hz, and region bounds
    are integer sample indices. Return complex peak-amplitude components in
    harmonic order, omitting harmonics at/above Nyquist. Phase uses absolute
    recording time (frame zero), so changing start_frame does not reset phase.
    This is an unfitted Fourier projection, not fitted delay/gain or FFT-bin
    interpolation. Choose coherent steady regions explicitly: leakage and
    nonstationarity can otherwise contaminate components. No windowing or DC
    subtraction is inferred. Requires NumPy; malformed/nonfinite inputs raise
    ValueError. Values are complex, so callers must encode real/imaginary parts
    explicitly when writing JSON.
    """
    import numpy as np
    values=np.asarray(audio)
    if values.ndim!=2 or np.iscomplexobj(values) or not np.isfinite(values).all():
        raise ValueError('Finite real (frames, channels) audio required')
    if (not np.isfinite(sample_rate) or sample_rate<=0 or not np.isfinite(frequency)
            or frequency<=0 or frequency>=sample_rate/2):
        raise ValueError('Positive frequency below Nyquist and positive sample rate required')
    if isinstance(max_harmonics,bool) or not isinstance(max_harmonics,int) or max_harmonics<1:
        raise ValueError('Positive integer harmonic count required')
    stop_frame=len(values) if stop_frame is None else stop_frame
    if any(isinstance(n,bool) or not isinstance(n,int) for n in (start_frame,stop_frame,channel)):
        raise ValueError('Integer frame bounds and channel required')
    if not (0<=start_frame<stop_frame<=len(values) and stop_frame-start_frame>=3 and 0<=channel<values.shape[1]):
        raise ValueError('Valid channel and region of at least three frames required')
    selected=values[start_frame:stop_frame,channel].astype(float)
    time=np.arange(start_frame,stop_frame)/sample_rate
    count=min(max_harmonics,int(np.ceil(sample_rate/(2*frequency)))-1)
    return np.asarray([2*np.mean(selected*np.exp(-2j*np.pi*frequency*k*time))
                       for k in range(1,count+1)])


@dataclass(frozen=True)
class HarmonicTrajectoryProjection:
    """Detached immutable values from a supplied-phase harmonic projection.

    Tuple fields ``harmonic_indices``, ``complex_sums``, ``components``,
    ``magnitudes``, ``powers`` and ``image_leakage`` have H entries in caller
    order. Complex sums are raw weighted sample sums; components are complex
    peak-amplitude coefficients, magnitudes their absolute values, and powers
    are magnitude squared / 2 in squared sample units. Powers are sinusoidal
    mean-square proxies, not an additive decomposition of signal energy.

    Support is [start_frame, stop_frame), ``frames`` samples, and one channel.
    ``window_sum``, ``window_sum_squares``, ``coherent_gain`` (sum / frames),
    ``effective_frames`` (sum squared / sum of squares), and ``component_scale``
    (2 / sum) record the gain convention. ``phase_span_cycles`` spans the first
    through last selected sample centers; ``step_frequency_range_hz`` bounds
    sample-to-sample phase increments times sample_rate, not a continuous-time
    instantaneous-frequency estimate.

    ``signed_harmonics`` orders the diagnostic basis as DC, +H, -H.
    ``basis_gram[i][j]`` is mean_window(exp(2j*pi*(k_j-k_i)*phase_cycles)).
    Its off-diagonals quantify finite-window coupling; ``image_leakage`` is
    abs(Gram[+h,-h]), and ``max_basis_leakage`` includes DC and every other
    signed basis. ``basis_rank`` uses B*float64_epsilon*largest singular value
    for B=2*H+1. ``condition_number`` is the Gram's singular-value ratio, or
    None when numerically rank deficient. These diagnostics neither correct
    projections nor bound contamination by unmodeled signals. No conditioning
    threshold or pass/fail policy is imposed. Complex values require explicit
    real/imaginary encoding for JSON. No audio, mutable arrays, or reset state
    are retained or owned by this result.
    """
    harmonic_indices: Tuple[int, ...]
    complex_sums: Tuple[complex, ...]
    components: Tuple[complex, ...]
    magnitudes: Tuple[float, ...]
    powers: Tuple[float, ...]
    sample_rate: float
    start_frame: int
    stop_frame: int
    frames: int
    channel: int
    window: str
    window_sum: float
    window_sum_squares: float
    coherent_gain: float
    effective_frames: float
    component_scale: float
    phase_span_cycles: float
    step_frequency_range_hz: Tuple[float, float]
    signed_harmonics: Tuple[int, ...]
    basis_gram: Tuple[Tuple[complex, ...], ...]
    basis_rank: int
    condition_number: Optional[float]
    max_basis_leakage: float
    image_leakage: Tuple[float, ...]


def harmonic_trajectory_projection(
        audio: object, phase_cycles: object, sample_rate: float, *,
        harmonic_indices: Sequence[int], start_frame: int = 0,
        stop_frame: Optional[int] = None, channel: int = 0,
        window: str = 'hann') -> HarmonicTrajectoryProjection:
    """Project real audio onto explicitly supplied harmonic phase trajectories.

    ``audio`` is finite real (frames, channels); ``phase_cycles`` is a finite
    real (frames,) unwrapped fundamental phase in cycles, supplied independently
    by the caller for every audio frame. Phase is never reset at start_frame.
    ``sample_rate`` is positive Hz; bounds select [start_frame, stop_frame),
    at least three frames. ``harmonic_indices`` is a nonempty sequence of unique
    positive integers; its order is preserved. Over the selected region every
    phase increment must be positive and, multiplied by the largest requested
    harmonic, strictly below 0.5 cycles/sample. This sampled Nyquist check cannot
    exclude between-sample modulation or aliasing already present in the audio.
    ``window`` is 'hann' (symmetric numpy.hanning, as in harmonic_levels) or
    'rectangular'. No harmonic is silently omitted and no channel is mixed.

    In float64/complex128 arithmetic, P_h=sum(w*x*exp(-2j*pi*h*phase_cycles)),
    C_h=2*P_h/sum(w), magnitude=abs(C_h), power=abs(C_h)**2/2. These are raw
    unfitted projections: no gain, phase, polarity, delay, DC removal, basis
    inversion, resampling or audio alteration is performed. For a stationary
    trajectory, Hann magnitudes agree with harmonic_levels up to floating-point
    expression ordering. Finite support couples positive/negative harmonics
    and DC; inspect the returned signed-basis Gram, rank, image leakage and
    conditioning before interpreting a coefficient as a sinusoid's amplitude.
    Leakage from arbitrary unmodeled content has no universal bound here.

    A projection onto an expected trajectory is NOT independent F0 selection,
    tracking, voicing, pitch-correctness, sonic or latency evidence. A known
    synthetic glide/vibrato can qualify the source's expected bands; consumers
    retain separate independent-pitch and complete-renderer acceptance tests.
    No expected pitch is communicated to any renderer by this analysis API.

    Returns detached immutable scalar/tuple values; caller owns inputs and
    output lifetime. There is no state, reset, file I/O or plugin interaction.
    NumPy is imported only on use. Invalid shape, phase/Hz range, bounds,
    channel, harmonics, window, nonfinite/complex input, or arithmetic overflow
    raises ValueError. Working storage is O(frames*(2*H+1)+(2*H+1)**2).
    """
    import math
    import operator
    import numpy as np

    def integer(value, name):
        try:
            if isinstance(value, (bool, np.bool_)):
                raise TypeError
            return operator.index(value)
        except TypeError as error:
            raise ValueError(name + ' must be an integer') from error

    def real_array(value, name):
        try:
            values = np.asarray(value)
            if values.dtype.kind not in 'iuf':
                raise ValueError
            values = np.asarray(values, dtype=np.float64)
        except (TypeError, ValueError, OverflowError) as error:
            raise ValueError(name + ' must be finite real numeric data') from error
        if not np.isfinite(values).all():
            raise ValueError(name + ' must be finite real numeric data')
        return values

    try:
        if isinstance(sample_rate, (bool, np.bool_)):
            raise ValueError
        rate = float(sample_rate)
    except (TypeError, ValueError, OverflowError) as error:
        raise ValueError('sample_rate must be positive finite Hz') from error
    if not math.isfinite(rate) or rate <= 0:
        raise ValueError('sample_rate must be positive finite Hz')
    values = real_array(audio, 'audio')
    phase = real_array(phase_cycles, 'phase_cycles')
    if (values.ndim != 2 or values.shape[1] < 1 or phase.ndim != 1
            or len(phase) != len(values)):
        raise ValueError('Require (frames, channels) audio and (frames,) phase_cycles')
    start = integer(start_frame, 'start_frame')
    stop = len(values) if stop_frame is None else integer(stop_frame, 'stop_frame')
    selected_channel = integer(channel, 'channel')
    if not (0 <= start < stop <= len(values) and stop-start >= 3
            and 0 <= selected_channel < values.shape[1]):
        raise ValueError('Require valid channel and region of at least three frames')
    try:
        harmonics = tuple(integer(h, 'harmonic index') for h in harmonic_indices)
    except TypeError as error:
        raise ValueError('harmonic_indices must be a nonempty integer sequence') from error
    if not harmonics or min(harmonics) < 1 or len(set(harmonics)) != len(harmonics):
        raise ValueError('Require unique positive harmonic indices')
    if not isinstance(window, str):
        raise ValueError("window must be 'hann' or 'rectangular'")
    weights = _analysis_window(stop-start, window)
    selected_phase = phase[start:stop]
    selected = values[start:stop, selected_channel]
    signed = (0,) + harmonics + tuple(-h for h in harmonics)
    try:
        with np.errstate(over='raise', invalid='raise', divide='raise'):
            increments = np.diff(selected_phase)
            if (not np.all(increments > 0)
                    or np.max(increments) >= .5/max(harmonics)):
                raise ValueError('Selected phase must advance below Nyquist for every harmonic')
            weight_sum = float(np.sum(weights))
            weight_squares = float(np.sum(weights*weights))
            basis = np.exp(2j*np.pi*np.asarray(signed, dtype=np.float64)[:, None]*selected_phase)
            sums = np.sum(selected*weights*basis[1:1+len(harmonics)].conj(), axis=1)
            scale = 2/weight_sum
            components = scale*sums
            magnitudes = np.abs(components)
            powers = magnitudes*magnitudes/2
            gram = (basis.conj()*weights) @ basis.T / weight_sum
            singular = np.linalg.svd(gram, compute_uv=False)
            rank = int(np.count_nonzero(singular > len(signed)*np.finfo(float).eps*singular[0]))
            condition = float(singular[0]/singular[-1]) if rank == len(signed) else None
            off_diagonal = np.abs(gram-np.diag(np.diag(gram)))
            step_hz = increments*rate
            span = float(selected_phase[-1]-selected_phase[0])
    except (FloatingPointError, np.linalg.LinAlgError, OverflowError) as error:
        raise ValueError('Projection exceeds finite float64 analysis range') from error
    return HarmonicTrajectoryProjection(
        harmonic_indices=harmonics, complex_sums=tuple(complex(v) for v in sums),
        components=tuple(complex(v) for v in components),
        magnitudes=tuple(float(v) for v in magnitudes), powers=tuple(float(v) for v in powers),
        sample_rate=rate, start_frame=start, stop_frame=stop, frames=stop-start,
        channel=selected_channel, window=window, window_sum=weight_sum,
        window_sum_squares=weight_squares, coherent_gain=weight_sum/(stop-start),
        effective_frames=weight_sum*weight_sum/weight_squares, component_scale=scale,
        phase_span_cycles=span,
        step_frequency_range_hz=(float(np.min(step_hz)), float(np.max(step_hz))),
        signed_harmonics=signed, basis_gram=tuple(tuple(complex(v) for v in row) for row in gram),
        basis_rank=rank, condition_number=condition,
        max_basis_leakage=float(np.max(off_diagonal)),
        image_leakage=tuple(float(abs(gram[1+i, 1+len(harmonics)+i])) for i in range(len(harmonics))))
