"""Lazy Pedalboard loading and explicit interleaved float32 renderer transport."""
from pathlib import Path
import subprocess


def load_plugin(path, **kwargs):
    """Load through the optional host backend without importing it for WAV-only work."""
    from pedalboard import load_plugin as load
    return load(str(path), **kwargs)


def render_float32(command, source):
    """Run an external renderer using stereo interleaved little-endian float32 I/O.

    source is (frames, 2). command already contains the consumer-specific control
    arguments. Validate byte count and finite samples; do not normalize, align,
    compensate latency, or mix stderr into the binary stdout stream.
    """
    import numpy as np
    source = np.asarray(source)
    if source.ndim != 2 or source.shape[1] != 2 or not len(source) or not np.isfinite(source).all():
        raise ValueError('Expected nonempty finite stereo input')
    raw = subprocess.run([str(arg) for arg in command], input=source.astype('<f4').tobytes(),
                         stdout=subprocess.PIPE, check=True).stdout
    if len(raw) != source.size * 4:
        raise ValueError('Invalid candidate output length')
    audio = np.frombuffer(raw, dtype='<f4').reshape(source.shape)
    if not np.isfinite(audio).all():
        raise ValueError('Invalid candidate output')
    return audio
