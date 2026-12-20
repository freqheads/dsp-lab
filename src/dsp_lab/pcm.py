"""Unnormalized stereo PCM24 export (channels, frames)."""
import wave
import numpy as np

def write_pcm24(path, audio, rate):
    """Write (2, frames) channel-first audio as stereo signed 24-bit PCM.

    Reject nonfinite/out-of-range samples instead of silently clipping them.
    The 8388607 multiplier intentionally maps positive full scale exactly;
    exported integer PCM is interleaved left/right, least-significant byte first.
    """
    if audio.shape[0] != 2 or not np.isfinite(audio).all():
        raise ValueError('Expected finite stereo audio')
    if np.max(np.abs(audio)) > 1:
        raise ValueError('Reference exceeds PCM range; lower reference output gain explicitly')
    # Quantize once, then split each signed integer into its three stored bytes.
    pcm = np.rint(audio.T.reshape(-1) * 8388607).astype(np.int32)
    octets = np.column_stack([pcm & 255, (pcm >> 8) & 255, (pcm >> 16) & 255]).astype(np.uint8)
    with wave.open(str(path), 'wb') as output:
        output.setparams((2, 3, rate, 0, 'NONE', 'not compressed'))
        output.writeframes(octets.tobytes())
