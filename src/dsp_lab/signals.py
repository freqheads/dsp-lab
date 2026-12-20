"""Parameterized stereo stimuli; plugin fixture suites belong to their consumers."""
import numpy as np


def generate(kind, *, sample_rate=48000, seconds=3., frequency=1000.,
             end_frequency=20000., level_db=-12., seed=42):
    """Build a stereo float32 stimulus from explicit physical settings.

    Frequencies and sample rate are in Hz; duration is in seconds. level_db
    controls sine/impulse peak amplitude or Gaussian noise standard deviation.
    No implicit fades, normalization, or plugin-specific recipes are applied.
    """
    if (not isinstance(sample_rate, int) or sample_rate <= 0 or not np.isfinite(seconds)
            or seconds <= 0 or not np.isfinite(level_db)):
        raise ValueError('Positive rate/duration and finite level required')
    frames = round(sample_rate * seconds)
    if frames < 1:
        raise ValueError('Duration produces no frames')
    amplitude = 10 ** (level_db / 20)
    if not np.isfinite(amplitude):
        raise ValueError('Level is outside finite range')
    # Keep intermediate math in full precision; pack to float32 only at export.
    t = time_axis(sample_rate, frames)
    if kind in ('tone', 'sweep') and not 0 < frequency < sample_rate / 2:
        raise ValueError('Frequency must be between zero and Nyquist')
    if kind == 'tone':
        x = tone(t, frequency, amplitude)
    elif kind == 'noise':
        x = normal_noise(amplitude, frames, seed=seed)
    elif kind == 'impulse':
        x = np.zeros(frames)
        x[0] = amplitude
    elif kind == 'sweep':
        if not 0 < end_frequency < sample_rate / 2 or frames < 2:
            raise ValueError('Sweep needs two frames and an end frequency below Nyquist')
        x = log_sweep(t, frequency, end_frequency, amplitude)
    else:
        raise ValueError('Unknown signal kind: ' + kind)
    return stereo(x)


def time_axis(sample_rate, frames):
    """Return sample timestamps in seconds, starting at zero and excluding the end."""
    return np.arange(frames) / sample_rate


def tone(time, frequency, amplitude=1.):
    """Return a sine at frequency Hz and linear peak amplitude for supplied timestamps."""
    return amplitude * np.sin(2 * np.pi * frequency * time)


def stereo(left, right=None):
    """Pack left/right sample vectors as (frames, 2) float32; omit right to duplicate left."""
    return np.stack([left, left if right is None else right], axis=1).astype('float32')


def linear_fade(time, duration, seconds):
    """Return linear fade-in/out multipliers; duration and fade length are seconds."""
    return np.minimum(1, np.minimum(time / seconds, (duration - time) / seconds))


def log_sweep(time, start_frequency, end_frequency, amplitude=1.):
    """Return a logarithmic chirp ending at the last supplied sample timestamp."""
    from scipy.signal import chirp
    return amplitude * chirp(time, start_frequency, time[-1], end_frequency, method='logarithmic')


def normal_noise(scale, shape, *, seed=42, discard=()):
    """Return reproducible Gaussian samples with an explicit RNG draw history.

    scale is the standard deviation; shape can be a frame count or array shape.
    discard contains (scale, shape) draws to consume first, so a consumer can
    reproduce an existing fixture sequence without retaining discarded audio.
    """
    rng = np.random.default_rng(seed)
    for discarded_scale, discarded_shape in discard:
        rng.normal(0, discarded_scale, discarded_shape)
    return rng.normal(0, scale, shape)


def level_window(time, *, start, end, inside, outside):
    """Return inside/outside linear levels, using strict start/end boundaries in seconds."""
    return np.where((time > start) & (time < end), inside, outside)
