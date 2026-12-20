"""Unnormalized stereo PCM24 export (channels, frames)."""
import wave
import numpy as np

def write_pcm24(path, audio, rate):
    if audio.shape[0] != 2 or not np.isfinite(audio).all():
        raise ValueError('Expected finite stereo audio')
    if np.max(np.abs(audio)) > 1:
        raise ValueError('Reference exceeds PCM range; lower reference output gain explicitly')
    pcm = np.rint(audio.T.reshape(-1) * 8388607).astype(np.int32)
    octets = np.column_stack([pcm & 255, (pcm >> 8) & 255, (pcm >> 16) & 255]).astype(np.uint8)
    with wave.open(str(path), 'wb') as output:
        output.setparams((2, 3, rate, 0, 'NONE', 'not compressed'))
        output.writeframes(octets.tobytes())
