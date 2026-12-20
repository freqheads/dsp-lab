#!/usr/bin/env python3
"""Compare stereo PCM exports without hidden gain, polarity or time fitting."""
import argparse
import hashlib
import json
from pathlib import Path
import wave

import numpy as np
from .metrics import rms, db


def read_wav(path):
    """Read stereo signed PCM16/24/32 WAV into (frames, 2) float64 at its stored rate."""
    with wave.open(str(path), 'rb') as stream:
        rate, channels, width = stream.getframerate(), stream.getnchannels(), stream.getsampwidth()
        if channels != 2 or width not in (2, 3, 4) or stream.getcomptype() != 'NONE':
            raise ValueError('Expected stereo integer PCM WAV, 16/24/32 bits')
        expected_bytes = stream.getnframes() * channels * width
        raw = stream.readframes(stream.getnframes())
        if len(raw) != expected_bytes:
            raise ValueError('Truncated WAV data')
    # NumPy has no native int24 dtype: assemble each little-endian triplet,
    # then sign-extend bit 23 before converting to normalized float samples.
    if width == 3:
        octets = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
        values = octets[:, 0] | octets[:, 1] << 8 | octets[:, 2] << 16
        values = (values ^ 0x800000) - 0x800000
    else:
        values = np.frombuffer(raw, dtype='<i2' if width == 2 else '<i4')
    audio = values.astype(np.float64).reshape(-1, 2) / (2 ** (8 * width - 1))
    if not len(audio):
        raise ValueError('Empty audio')
    return rate, audio


def stats(audio):
    """Summarize level, per-channel DC, silence and near-full-scale sample counts."""
    return {'rms_dbfs': db(rms(audio)), 'peak_dbfs': db(np.max(np.abs(audio))),
            'dc_per_channel': np.mean(audio, axis=0).tolist(),
            'clipped_samples': int(np.sum(np.abs(audio) >= 1 - 2**-15)),
            'silent': bool(np.max(np.abs(audio)) < 1e-8)}


def compare(reference, candidate, rate, offset=0):
    """Compare equal-size stereo arrays at a known rate with an explicit sample offset.

    No automatic alignment, gain fitting or polarity correction is performed.
    Positive offset means the candidate arrives later, so its start is trimmed.
    Return scalar measurements; the consumer defines its acceptance criteria.
    """
    reference, candidate = np.asarray(reference), np.asarray(candidate)
    if (reference.ndim != 2 or reference.shape[1] != 2 or candidate.ndim != 2
            or candidate.shape[1] != 2 or not np.isrealobj(reference) or not np.isrealobj(candidate)
            or not np.isfinite(reference).all() or not np.isfinite(candidate).all()):
        raise ValueError('Expected finite real stereo arrays')
    if not np.isfinite(rate) or rate <= 0:
        raise ValueError('Positive finite sample rate required')
    if not isinstance(offset, (int, np.integer)) or isinstance(offset, bool):
        raise ValueError('Offset must be an integer sample count')
    if reference.shape != candidate.shape:
        raise ValueError('Frame/channel counts differ; export the same duration')
    original_frames = len(reference)
    if abs(offset) >= original_frames:
        raise ValueError('Offset leaves no overlap')
    # Positive offset means candidate arrives later; trim candidate start/reference end.
    if offset > 0:
        candidate, reference = candidate[offset:], reference[:-offset]
    elif offset < 0:
        reference, candidate = reference[-offset:], candidate[:offset]
    if len(reference) < 1024:
        raise ValueError('At least 1024 overlapping frames required')
    difference = candidate - reference
    energy = float(np.sum(reference * reference))
    other = float(np.sum(candidate * candidate))
    correlation = float(np.sum(reference * candidate) / np.sqrt(energy * other)) if energy and other else None
    window_size = min(4096, len(reference))
    # Channelwise magnitude spectra retain stereo energy (no mono phase cancellation).
    window = np.hanning(window_size)[:, None]
    spectra = []
    for audio in (reference, candidate):
        power = np.zeros((window_size//2+1, 2))
        windows = 0
        for i in range(0, len(audio)-window_size+1, window_size//2):
            power += np.abs(np.fft.rfft(audio[i:i+window_size] * window, axis=0))**2
            windows += 1
        spectra.append(power / windows)
    ref_mag, cand_mag = (np.sqrt(p) for p in spectra)
    active = ref_mag > max(float(np.max(ref_mag)) * 1e-4, 1e-10)
    spectral_error = float(np.sqrt(np.mean((20*np.log10(np.maximum(cand_mag[active], 1e-10) /
                                                    ref_mag[active]))**2))) if np.any(active) else None
    # Envelope blocks describe 10 ms of audio. Very short valid comparisons
    # use their whole overlap rather than producing an empty/NaN envelope.
    block = min(len(reference), max(1, round(rate*.01)))
    end = len(reference)//block * block
    envelopes = [np.sqrt(np.mean(a[:end].reshape(-1, block, 2)**2, axis=1))
                 for a in (reference, candidate)]
    return {'original_frames': original_frames, 'compared_frames': len(reference),
            'candidate_offset_frames': offset, 'sample_rate': rate,
            'reference': stats(reference), 'candidate': stats(candidate),
            'residual_rms_dbfs': db(rms(difference)),
            'snr_db': db(rms(reference) / max(rms(difference), 1e-12)) if energy else None,
            'correlation': correlation, 'level_delta_db': db(rms(candidate)) - db(rms(reference)),
            'envelope_rmse': rms(envelopes[1]-envelopes[0]),
            'spectral_magnitude_rmse_db': spectral_error,
            'normalization': 'none', 'status': 'measurement_only_not_a_compatibility_verdict'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path); parser.add_argument('candidate', type=Path)
    parser.add_argument('--offset-frames', type=int, default=0)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    try:
        rate, reference = read_wav(args.reference)
        other_rate, candidate = read_wav(args.candidate)
        if rate != other_rate:
            raise ValueError('Sample rates differ; resample explicitly before comparison')
        result = compare(reference, candidate, rate, args.offset_frames)
        result['inputs'] = {label: {'path': str(path), 'sha256': hashlib.sha256(path.read_bytes()).hexdigest()}
                            for label,path in [('reference',args.reference),('candidate',args.candidate)]}
        args.output.write_text(json.dumps(result, indent=2, allow_nan=False)+'\n')
        print(json.dumps(result, indent=2, allow_nan=False))
    except (ValueError, OSError, wave.Error) as error:
        parser.exit(1, f'{error}\n')


if __name__ == '__main__':
    main()
