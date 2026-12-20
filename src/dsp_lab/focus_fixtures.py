"""Frozen focus v1 fixtures; changing these samples requires a new profile."""
import itertools
from pathlib import Path
import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
PROBE_NAMES = tuple(f'tone_{f}_{db}' for f, db in
                    itertools.product([60, 250, 1000, 4000, 10000], [-30, -12, -3])) + (
                        'step_80', 'step_500', 'step_3000', 'multitone', 'noise', 'burst', 'stereo')

def probe(name):
    """Generate one original three-second float32 stereo fixture, without files."""
    if name not in PROBE_NAMES:
        raise ValueError('Unknown procedural probe: ' + name)
    t = np.arange(3 * SR) / SR
    def step(f):
        return np.sin(2 * np.pi * f * t) * np.where((t > .5) & (t < 1.5), .7, .03)
    if name == 'stereo':
        return np.stack([step(80), step(3000)], axis=1).astype('float32')
    if name.startswith('tone_'):
        _, f, db = name.split('_')
        x = 10 ** (int(db) / 20) * np.sin(2 * np.pi * int(f) * t)
    elif name.startswith('step_'):
        x = step(int(name.split('_')[1]))
    elif name == 'multitone':
        x = sum(.12 * np.sin(2 * np.pi * f * t) for f in [60, 240, 1000, 4000, 10000])
    else:
        rng = np.random.default_rng(42)
        if name == 'burst':
            rng.normal(0, .08, len(t))  # Preserve the original RNG sequence.
        x = rng.normal(0, .15 if name == 'burst' else .08, len(t))
        if name == 'burst':
            x *= np.mod(t, .5) < .08
    return np.stack([x, x], axis=1).astype('float32')

def generate(root, names=PROBE_NAMES):
    """Explicit export for manual rendering; validators use probe() directly."""
    root.mkdir(parents=True, exist_ok=True)
    for name in names:
        wavfile.write(root / (name + '.wav'), SR, probe(name))
