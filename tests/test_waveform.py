import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
import wave

import mido
import numpy as np

from dsp_lab import waveform as compare



class ComparisonTests(unittest.TestCase):
    def setUp(self):
        rng = np.random.default_rng(1)
        self.audio = rng.uniform(-.3, .3, (8000, 2))

    def test_identity_gain_polarity_delay(self):
        same = compare.compare(self.audio, self.audio, 48000)
        self.assertEqual(same['residual_rms_dbfs'], -240)
        self.assertAlmostEqual(same['correlation'], 1)
        gain = compare.compare(self.audio, self.audio*.5, 48000)
        self.assertAlmostEqual(gain['level_delta_db'], -6.020599913)
        self.assertAlmostEqual(gain['spectral_magnitude_rmse_db'], 6.020599913)
        inverted = compare.compare(self.audio, -self.audio, 48000)
        self.assertAlmostEqual(inverted['correlation'], -1)
        self.assertAlmostEqual(inverted['spectral_magnitude_rmse_db'], 0)
        delayed = np.vstack([np.zeros((19, 2)), self.audio[:-19]])
        self.assertEqual(compare.compare(self.audio, delayed, 48000, 19)['residual_rms_dbfs'], -240)
        self.assertGreater(compare.compare(self.audio, delayed, 48000)['residual_rms_dbfs'], -30)

    def test_silence_and_invalid_overlap(self):
        report = compare.compare(self.audio*0, self.audio*0, 48000)
        self.assertIsNone(report['correlation']); self.assertIsNone(report['snr_db'])
        self.assertIsNone(report['spectral_magnitude_rmse_db'])
        with self.assertRaises(ValueError): compare.compare(self.audio, self.audio[:-1], 48000)
        with self.assertRaises(ValueError): compare.compare(self.audio, self.audio, 48000, 8000)

    def test_pcm_decoding(self):
        with tempfile.TemporaryDirectory() as temp:
            for width in (2, 3, 4):
                path = Path(temp)/'test.wav'
                values = [-2**(width*8-1), 0, 2**(width*8-2), -2**(width*8-2)]
                with wave.open(str(path), 'wb') as out:
                    out.setparams((2, width, 48000, 0, 'NONE', 'not compressed'))
                    out.writeframes(b''.join(v.to_bytes(width, 'little', signed=True) for v in values))
                rate, samples = compare.read_wav(path)
                self.assertEqual(rate, 48000)
                np.testing.assert_array_equal(samples, [[-1, 0], [.5, -.5]])

    def test_truncated_pcm_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'truncated.wav'
            with wave.open(str(path), 'wb') as output:
                output.setparams((2, 3, 48000, 0, 'NONE', 'not compressed'))
                output.writeframes(b'\x00'*120)
            path.write_bytes(path.read_bytes()[:-1])
            with self.assertRaises(ValueError): compare.read_wav(path)



if __name__ == '__main__': unittest.main()
