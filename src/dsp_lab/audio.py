"""Explicit historical WAV input policies; no automatic resampling."""
import numpy as np
from scipy.io import wavfile

def read_stereo(p, sample_rate=44100):
    """Read finite stereo WAV at the selected rate, normalizing integer PCM to float.

    Unsigned PCM8 is centered at 128; signed PCM uses its negative full-scale
    magnitude. Floating-point input retains its scale. No resampling is done.
    """
    sr,x=wavfile.read(p)
    if np.issubdtype(x.dtype,np.integer):
        info=np.iinfo(x.dtype)
        x=(x.astype(float)-128)/128 if x.dtype==np.uint8 else x.astype(float)/max(abs(info.min),info.max)
    x=np.asarray(x,dtype=float)
    if x.ndim==1: x=x[:,None]
    if sr!=sample_rate or x.shape[1]!=2 or not np.isfinite(x).all(): raise ValueError(f"{p}: expected finite {sample_rate} Hz stereo")
    return x

def read_float32_stereo(path, sample_rate=48000):
    """Read stereo IEEE float32 WAV without changing amplitude, rate, or channel count."""
    sr, x = wavfile.read(path)
    if sr != sample_rate or x.dtype != np.float32 or x.ndim != 2 or x.shape[1] != 2 or not np.isfinite(x).all():
        raise ValueError(f'Expected finite stereo float32 {sample_rate} Hz: {path}')
    return x
