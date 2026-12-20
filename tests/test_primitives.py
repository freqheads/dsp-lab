import unittest
import numpy as np

from dsp_lab import metrics, signals
from dsp_lab.midi import encode_event


class GenericPrimitives(unittest.TestCase):
    def test_parameterized_signals_and_repeatable_noise(self):
        tone = signals.generate('tone', sample_rate=8000, seconds=1, frequency=500, level_db=-6)
        self.assertEqual(tone.shape, (8000, 2))
        self.assertEqual(tone.dtype, np.float32)
        np.testing.assert_array_equal(tone[:, 0], tone[:, 1])
        self.assertAlmostEqual(metrics.rms(tone), 10**(-6/20)/np.sqrt(2), places=6)
        a = signals.normal_noise(.1, (128, 2), seed=7)
        np.testing.assert_array_equal(a, signals.normal_noise(.1, (128, 2), seed=7))
        self.assertFalse(np.array_equal(a, signals.normal_noise(.1, (128, 2), seed=8)))
        impulse = signals.generate('impulse', sample_rate=8000, seconds=.1, level_db=0)
        self.assertEqual(np.count_nonzero(impulse), 2)
        self.assertEqual(impulse[0].tolist(), [1, 1])
        for arguments in ({'frequency': 25000}, {'seconds': 0}, {'sample_rate': 0}):
            with self.assertRaises(ValueError): signals.generate('tone', **arguments)

    def test_explicit_analysis_regions_bands_and_alignment(self):
        rate = 8000
        time = signals.time_axis(rate, rate*2)
        audio = signals.stereo(signals.tone(time, 1000, .5) + signals.tone(time, 3000, .125))
        harmonic = metrics.harmonic_levels(audio, 1000, rate, min_frames=rate)
        self.assertAlmostEqual(harmonic[0], metrics.db(.5), places=5)
        self.assertAlmostEqual(harmonic[2], metrics.db(.125), places=5)
        self.assertEqual(metrics.harmonic_levels(audio, 1000, rate, start_frame=len(audio)), [])
        bands = metrics.band_energy_db(audio, rate, [0, 500, 1500, 4001],
                                       nperseg=1024, noverlap=512, power_floor=1e-10)
        self.assertEqual(bands.shape[0], 3)
        noise = signals.normal_noise(.1, (8000, 2), seed=3)
        delayed = np.concatenate((np.zeros((13, 2)), noise[:-13]))
        reference, candidate, lag = metrics.aligned_by_correlation(noise, delayed, maxlag=100)
        self.assertEqual(lag, -13)
        np.testing.assert_array_equal(reference, candidate)

    def test_midi_bend_range_is_a_consumer_choice(self):
        self.assertEqual(encode_event('bend', 0, 2, bend_range_semitones=2).pitch, 8191)
        self.assertEqual(encode_event('bend', 0, 2, bend_range_semitones=3).pitch, 5461)
        with self.assertRaises(ValueError): encode_event('bend', 0, 2, bend_range_semitones=0)


if __name__ == '__main__': unittest.main()
