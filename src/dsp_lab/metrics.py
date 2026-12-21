"""Generic scalar, alignment, harmonic and band-energy measurements."""
import numpy as np


def rms(audio, *, dtype=None):
    """Measure linear RMS; dtype lets the caller explicitly choose accumulation precision."""
    values = np.asarray(audio, dtype=dtype)
    return float(np.sqrt(np.mean(values * values)))


def db(value, *, floor=1e-12):
    """Convert a linear amplitude ratio to dB, clamping to the supplied positive floor."""
    return float(20 * np.log10(max(float(value), floor)))


def aligned_by_correlation(reference, candidate, *, maxlag, channel=0):
    """Trim two (frames, channels) arrays using a measured correlation peak.

    maxlag bounds the search in samples; channel selects the timing reference.
    A negative returned lag means the candidate is later. This operation fits
    timing and is separate from waveform.compare(), whose default offset is zero.
    """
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
    selected = audio[start_frame:stop_frame, channel]
    if len(selected) < max(3, min_frames):
        return []
    time = np.arange(len(selected)) / sample_rate
    window = np.hanning(len(selected))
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


def spectral_peak(audio, sample_rate, low_hz, high_hz, *, channel=0,
                  oversampling=8, amplitude_floor=1e-12):
    """Measure the strongest Hann-windowed peak within an explicit Hz band.

    audio has shape (frames, channels), with at least 16 finite frames. The
    positive search band must end below Nyquist. oversampling is an integer
    FFT zero-padding factor from 1 to 32; it does not add signal information.
    DC is removed for this measurement only. A three-bin log-parabolic
    interpolation refines an interior peak; boundary peaks are not refined.

    Returns frequency_hz (or None for silence), amplitude_dbfs, edge_peak,
    bin_spacing_hz and observation_seconds. Silence means every demeaned input
    sample is at or below the positive linear amplitude_floor. amplitude_dbfs
    is the interpolated Hann amplitude estimate, not an acceptance criterion.
    Peak frequency is not necessarily fundamental frequency: the caller must
    choose a justified band and qualify weak/absent fundamentals, modulation
    and mixtures. edge_peak marks a search-boundary result requiring review.

    Does not align, resample or modify caller audio and does not infer a match.
    Invalid geometry, nonfinite input or a band with no FFT bins raises
    ValueError. Sub-bin precision must be qualified for the measured material.
    """
    values = np.asarray(audio, dtype=np.float64)
    if (values.ndim != 2 or len(values) < 16 or values.shape[1] == 0
            or type(channel) is not int or not 0 <= channel < values.shape[1]
            or not np.isfinite(values).all()):
        raise ValueError('Expected at least 16 finite frames and a valid channel')
    if (not np.isfinite([sample_rate, low_hz, high_hz, amplitude_floor]).all()
            or not 0 < low_hz < high_hz < sample_rate / 2
            or amplitude_floor <= 0 or type(oversampling) is not int
            or not 1 <= oversampling <= 32):
        raise ValueError('Invalid spectral peak band, rate, floor or padding')
    selected = values[:, channel] - values[:, channel].mean()
    nfft = len(selected) * oversampling
    frequencies = np.fft.rfftfreq(nfft, 1 / sample_rate)
    bins = np.flatnonzero((frequencies >= low_hz) & (frequencies <= high_hz))
    if len(bins) == 0:
        raise ValueError('Search band contains no FFT bins')
    result = dict(frequency_hz=None, amplitude_dbfs=None, edge_peak=False,
                  bin_spacing_hz=float(sample_rate / nfft),
                  observation_seconds=float(len(selected) / sample_rate))
    if np.max(np.abs(selected)) <= amplitude_floor:
        return result
    window = np.hanning(len(selected))
    magnitudes = 2 * np.abs(np.fft.rfft(selected * window, n=nfft)) / window.sum()
    index = int(bins[np.argmax(magnitudes[bins])])
    edge = bool(index == bins[0] or index == bins[-1])
    delta = 0.0
    amplitude = float(magnitudes[index])
    if not edge:
        left, center, right = np.log(np.maximum(magnitudes[index-1:index+2], amplitude_floor))
        curvature = left - 2 * center + right
        if curvature < 0:
            delta = float(np.clip(0.5 * (left - right) / curvature, -0.5, 0.5))
            amplitude = float(np.exp(center - 0.25 * (left - right) * delta))
    result.update(frequency_hz=float((index + delta) * sample_rate / nfft),
                  amplitude_dbfs=db(amplitude, floor=amplitude_floor), edge_peak=edge)
    return result


def spectral_peak_track(audio, sample_rate, low_hz, high_hz, *, window_frames,
                        hop_frames, channel=0, oversampling=8, amplitude_floor=1e-12):
    """Measure bounded spectral peaks in complete caller-sized sliding windows.

    Uses spectral_peak with identical band/channel/padding/floor policy for
    every window. Returns a list of measurement dicts with start_frame and
    center_seconds. Incomplete final windows are excluded; a signal shorter
    than window_frames raises ValueError. No automatic search-band tracking,
    temporal smoothing, phase alignment, silence replacement or drift fit is
    applied. The caller interprets frequency changes and search-edge flags.
    """
    values = np.asarray(audio)
    if (type(window_frames) is not int or window_frames < 16
            or type(hop_frames) is not int or hop_frames < 1
            or values.ndim != 2 or len(values) < window_frames
            or not np.isfinite(values).all()):
        raise ValueError('Invalid peak-track geometry or nonfinite audio')
    result = []
    for start in range(0, len(values) - window_frames + 1, hop_frames):
        row = spectral_peak(values[start:start+window_frames], sample_rate, low_hz,
                            high_hz, channel=channel, oversampling=oversampling,
                            amplitude_floor=amplitude_floor)
        row.update(start_frame=start, center_seconds=float((start + window_frames / 2) / sample_rate))
        result.append(row)
    return result


def harmonic_profile(audio, frequency, sample_rate, *, max_harmonics=10,
                     channel=0, amplitude_floor=1e-6):
    """Measure absolute levels and phase relationships of a periodic component.

    audio is finite (frames, channels), at least 16 frames; frequency and
    sample_rate are positive Hz with frequency below Nyquist. The caller must
    establish the fundamental and stationarity. A grain/formant dominant peak
    is not automatically a fundamental. max_harmonics is a positive integer;
    harmonics at or above Nyquist are omitted. amplitude_floor is a positive
    linear amplitude reliability floor, not a matching tolerance.

    Returns one dict per harmonic: harmonic, amplitude_dbfs, phase_radians,
    level_relative_fundamental_db and shape_phase_radians. Unreliable phases
    and ratios are None. shape_phase_radians is wrapped phi_h - h*phi_1, which
    removes a constant time origin analytically for a stationary periodic
    waveform. It is NOT a fitted audio shift or a waveform-similarity score.
    Raw levels and absolute phases remain available; caller audio is untouched.
    Hann-windowed projections can be unreliable for short/inharmonic/drifting
    signals even above the floor; no stationarity or acceptance is inferred.
    """
    values=np.asarray(audio,dtype=np.float64)
    if (values.ndim!=2 or len(values)<16 or values.shape[1]==0
            or type(channel) is not int or not 0<=channel<values.shape[1]
            or not np.isfinite(values).all()
            or not np.isfinite([frequency,sample_rate,amplitude_floor]).all()
            or not 0<frequency<sample_rate/2 or amplitude_floor<=0
            or type(max_harmonics) is not int or max_harmonics<1):
        raise ValueError('Invalid harmonic-profile audio, geometry or policy')
    selected=values[:,channel]
    window=np.hanning(len(selected))
    time=np.arange(len(selected))/sample_rate
    phasors=[]
    for harmonic in range(1,max_harmonics+1):
        if harmonic*frequency>=sample_rate/2:break
        phasors.append(2*np.sum(selected*window*np.exp(-2j*np.pi*frequency*harmonic*time))/window.sum())
    fundamental=abs(phasors[0]);base_phase=float(np.angle(phasors[0]))
    result=[]
    for harmonic,phasor in enumerate(phasors,1):
        amplitude=float(abs(phasor));phase=float(np.angle(phasor))
        reliable=amplitude>amplitude_floor
        paired=reliable and fundamental>amplitude_floor
        result.append(dict(harmonic=harmonic,amplitude_dbfs=db(amplitude,floor=amplitude_floor),
                           phase_radians=phase if reliable else None,
                           level_relative_fundamental_db=db(amplitude/fundamental) if paired else None,
                           shape_phase_radians=float(np.angle(np.exp(1j*(phase-harmonic*base_phase)))) if paired else None))
    return result


def phase_evolution(audio, sample_rate, *, carrier_hz, band_hz, window_frames,
                    hop_frames, channel, window, amplitude_floor,
                    start_frame=0, stop_frame=None):
    """Measure carrier-relative phase evolution without fitting or aligning audio.

    audio is real finite (frames, channels); rate/carrier/band endpoints are Hz.
    Select an explicit channel, region, window ('hann' or 'boxcar'), positive
    linear amplitude_floor, window_frames >=16 and hop_frames >=1. Complete
    windows only are measured; an incomplete tail is counted but not padded.
    Each window is demeaned and projected on a fixed cosine/sine carrier about
    its sample-center (start + (window_frames-1)/2). phase_radians is that raw
    carrier-centered phase, with cosine phase0; residual_phase_radians removes
    only the declared carrier's advance from frame0. Caller audio is untouched.

    band_hz=(low,high), with 0<low<carrier<high<Nyquist, is a DECLARED component
    frequency bound, NOT a band-pass filter or a fitted/selected frequency.
    Projections include leakage/interference and attenuate off-carrier signals
    according to the window response. The caller must establish an isolated
    component and suitable window/band; a grain/formant peak need not be f0.
    Above-floor amplitude alone does not establish reliability or stationarity.

    Returns policy plus rows with window bounds, real/imaginary quadrature
    projection, amplitude, phase and adjacent
    principal residual_phase_increment_radians. principal_frequency_hz equals
    carrier + increment/(2*pi*hop_seconds); phase_rate_hz/period_frames are
    supplied only when the declared band lies STRICTLY inside carrier +/-
    rate/(2*hop) and that principal rate lies inside the band. This is an
    interval-average phase rate, including any phase jump, not an instantaneous
    frequency or reset detector. Other rates separated by rate/hop are aliased;
    actual band violations, jumps or multi-component beating can be ambiguous
    even when the declared bound is safe. No alternate unwrap branch is chosen.

    accumulated_principal_residual_radians sums principal increments; it is NOT
    a uniquely unwrapped physical phase. Constant phase offsets change raw
    phases but cancel from increments for an isolated resolved component.
    Windows at/below amplitude_floor have None phases/rates. Gaps break the
    accumulation into separately numbered segments; no phase bridges a gap.
    Invalid/nonfinite geometry, policy, audio or projection raises ValueError.
    There is no normalization, timing/pitch/gain fit or fidelity verdict.
    """
    if np.iscomplexobj(audio):
        raise ValueError('Phase evolution requires real audio')
    values = np.asarray(audio, dtype=np.float64)
    try:
        low, high = band_hz
        numeric = np.asarray([sample_rate, carrier_hz, low, high, amplitude_floor],
                             dtype=np.float64)
    except (TypeError, ValueError) as error:
        raise ValueError('Expected a two-endpoint phase-frequency band') from error
    sample_rate, carrier_hz, low, high, amplitude_floor = numeric
    if stop_frame is None:
        stop_frame = len(values) if values.ndim else 0
    if (values.ndim != 2 or values.shape[1] == 0 or not np.isfinite(values).all()
            or type(channel) is not int or not 0 <= channel < values.shape[1]
            or type(window_frames) is not int or window_frames < 16
            or type(hop_frames) is not int or hop_frames < 1
            or type(start_frame) is not int or type(stop_frame) is not int
            or not 0 <= start_frame < stop_frame <= len(values)
            or stop_frame - start_frame < window_frames
            or not np.isfinite(numeric).all() or amplitude_floor <= 0
            or not 0 < low < carrier_hz < high < sample_rate / 2
            or window not in ('hann', 'boxcar')):
        raise ValueError('Invalid phase-evolution audio, geometry or policy')
    rate, carrier = float(sample_rate), float(carrier_hz)
    weights = np.hanning(window_frames) if window == 'hann' else np.ones(window_frames)
    local_time = (np.arange(window_frames) - (window_frames - 1) / 2) / rate
    projection = weights * np.exp(-2j * np.pi * carrier * local_time) * (2 / weights.sum())
    hop_nyquist = rate / (2 * hop_frames)
    safe_band = bool(low > carrier - hop_nyquist and high < carrier + hop_nyquist)
    rows, previous, segment = [], None, -1
    accumulated = 0.0
    for start in range(start_frame, stop_frame - window_frames + 1, hop_frames):
        center = start + (window_frames - 1) / 2
        selected = values[start:start + window_frames, channel]
        try:
            with np.errstate(over='raise', invalid='raise'):
                phasor = np.sum((selected - selected.mean()) * projection)
                amplitude = float(abs(phasor))
        except FloatingPointError as error:
            raise ValueError('Nonfinite phase projection') from error
        if not np.isfinite([phasor.real, phasor.imag, amplitude]).all():
            raise ValueError('Nonfinite phase projection')
        row = dict(start_frame=start, stop_frame=start + window_frames,
                   center_frame=float(center), center_seconds=float(center / rate),
                   projection_real=float(phasor.real), projection_imag=float(phasor.imag),
                   projection_amplitude=amplitude,
                   phase_radians=None, residual_phase_radians=None,
                   residual_phase_increment_radians=None,
                   accumulated_principal_residual_radians=None,
                   principal_frequency_hz=None, phase_rate_hz=None,
                   period_frames=None, principal_rate_in_declared_band=None,
                   segment=None)
        if amplitude > amplitude_floor:
            phase = float(np.angle(phasor))
            residual = float(np.angle(np.exp(1j * (phase - 2 * np.pi * carrier * center / rate))))
            row.update(phase_radians=phase, residual_phase_radians=residual)
            if previous is None:
                segment += 1
                accumulated = 0.0
            else:
                increment = float(np.angle(np.exp(1j * (residual - previous))))
                principal = carrier + increment * rate / (2 * np.pi * hop_frames)
                in_band = bool(low <= principal <= high)
                accumulated += increment
                row.update(residual_phase_increment_radians=increment,
                           principal_frequency_hz=float(principal),
                           principal_rate_in_declared_band=in_band)
                if safe_band and in_band:
                    row.update(phase_rate_hz=float(principal),
                               period_frames=float(rate / principal))
            row.update(segment=segment,
                       accumulated_principal_residual_radians=float(accumulated))
            previous = residual
        else:
            previous = None
        rows.append(row)
    return dict(sample_rate=rate, carrier_hz=carrier,
                declared_band_hz=[float(low), float(high)],
                band_role='declared component bound; no band-pass filtering',
                window=window, window_frames=window_frames, hop_frames=hop_frames,
                channel=channel, amplitude_floor=float(amplitude_floor),
                region=[start_frame, stop_frame],
                excluded_tail_frames=stop_frame - rows[-1]['stop_frame'],
                residual_hop_nyquist_hz=float(hop_nyquist),
                aliased_rate_spacing_hz=float(rate / hop_frames),
                declared_band_within_principal_interval=safe_band,
                phase_rate_policy='conditional interval-average rate, not instantaneous frequency',
                unwrap_policy='principal increments only; gaps start new segments',
                normalization='none', alignment='none',
                status='measurement_only_not_a_fidelity_verdict', rows=rows)
