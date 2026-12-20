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
