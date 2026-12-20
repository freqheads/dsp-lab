"""Time-resolved nine-band spectral energy, preserving Focus v1 defaults."""
import numpy as np
from scipy.signal import stft

def features(x, sample_rate=48000):
    f, _, z = stft(x.T, fs=sample_rate, nperseg=2048, noverlap=1536, axis=-1)
    power = np.abs(z) ** 2
    edges = [0, 100, 250, 500, 1000, 2000, 4000, 8000, 16000, sample_rate / 2 + 1]
    return np.stack([10 * np.log10(np.maximum(power[:, (f >= a) & (f < b)].sum(axis=1), 1e-10))
                     for a, b in zip(edges, edges[1:])])

def rms(x):
    return float(np.sqrt(np.mean(np.asarray(x, dtype=np.float64) ** 2)))
