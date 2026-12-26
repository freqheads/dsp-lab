"""Lazy Pedalboard loading and explicit interleaved float32 renderer transport."""
from pathlib import Path
import subprocess


def load_plugin(path, **kwargs):
    """Load through the optional host backend without importing it for WAV-only work."""
    from pedalboard import load_plugin as load
    return load(str(path), **kwargs)


def render_float32(command, source, *, timeout=None):
    """Run an external renderer using stereo interleaved little-endian float32 I/O.

    source is (frames, 2). command already contains the consumer-specific control
    arguments. Validate byte count and finite samples; do not normalize, align,
    compensate latency, or mix stderr into the binary stdout stream. timeout
    is optional elapsed seconds, forwarded to subprocess.run; None preserves
    the unbounded default. TimeoutExpired propagates after subprocess.run
    kills/waits for its immediate child. The caller owns scratch-file cleanup,
    descendant/process-group policy and any whole-study execution budget.
    """
    import numpy as np
    source = np.asarray(source)
    if source.ndim != 2 or source.shape[1] != 2 or not len(source) or not np.isfinite(source).all():
        raise ValueError('Expected nonempty finite stereo input')
    raw = subprocess.run([str(arg) for arg in command], input=source.astype('<f4').tobytes(),
                         stdout=subprocess.PIPE, check=True, timeout=timeout).stdout
    if len(raw) != source.size * 4:
        raise ValueError('Invalid candidate output length')
    audio = np.frombuffer(raw, dtype='<f4').reshape(source.shape)
    if not np.isfinite(audio).all():
        raise ValueError('Invalid candidate output')
    return audio


def apply_controls(plugin, controls, *, numeric_atol=1e-6):
    """Set an explicit control map, then return JSON-safe physical-unit readbacks.

    All requested controls are set before any readback is accepted, so coupled
    controls cannot silently invalidate an earlier check. Names, units, enum
    strings and tolerance come from the caller. Host wrapper objects are
    converted according to the requested bool/string/numeric type.
    """
    import math
    if not isinstance(controls, dict) or not math.isfinite(numeric_atol) or numeric_atol < 0:
        raise ValueError('Provide a control object and finite nonnegative tolerance')
    for name, value in controls.items():
        if name not in plugin.parameters:
            raise ValueError('Unknown parameter: ' + name)
        scalar = isinstance(value, (bool, str, int, float))
        nonfinite = isinstance(value, (int, float)) and not math.isfinite(value)
        if not scalar or nonfinite:
            raise ValueError('Controls must contain finite JSON scalars')
    for name, value in controls.items():
        setattr(plugin, name, value)
    applied = {}
    for name, requested in controls.items():
        actual = getattr(plugin, name)
        if isinstance(requested, bool):
            actual = bool(actual)
            accepted = actual == requested
        elif isinstance(requested, str):
            actual = str(actual)
            accepted = actual == requested
        else:
            actual = float(actual)
            accepted = math.isfinite(actual) and math.isclose(actual, requested, abs_tol=numeric_atol, rel_tol=0)
        if not accepted:
            raise ValueError(f'{name}: requested {requested!r}, read back {actual!r}')
        applied[name] = actual
    return applied
