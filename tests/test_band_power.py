"""Absolute power is checked against time-domain Parseval and a direct DFT."""
import json
import os
from pathlib import Path
import subprocess
import sys
import unittest

import numpy as np

from dsp_lab.metrics import band_energy_db, band_power_dbfs as metrics_band_power_dbfs
from dsp_lab.signals import normal_noise, time_axis, tone
from dsp_lab.spectral import band_power_dbfs


class BandPowerDbfs(unittest.TestCase):
    def measure(self, audio, *, nfft=256, hop=128, **kwargs):
        return band_power_dbfs(audio, 48000, [(0, 24000)], nfft=nfft, hop=hop, **kwargs)

    def test_parseval_periodic_hann_boxcar_and_custom_even_odd(self):
        audio = normal_noise(.3, (531, 3), seed=901)
        for nfft in (127, 128):
            for window in ('hann', 'boxcar', np.linspace(-.4, .8, nfft)):
                with self.subTest(nfft=nfft, window=str(window)[:10]):
                    result = self.measure(audio, nfft=nfft, hop=37, window=window)
                    if isinstance(window, str):
                        weights = np.hanning(nfft + 1)[:-1] if window == 'hann' else np.ones(nfft)
                    else:
                        weights = window
                    expected = [np.sum((audio[start:start+nfft] * weights[:, None])**2, axis=0)
                                / np.sum(weights**2) for start in result['frame_start_samples']]
                    np.testing.assert_allclose(result['power'][:, 0, :], expected, rtol=8e-15, atol=1e-16)
                    np.testing.assert_allclose(result['levels_dbfs'][:, 0, :], 10*np.log10(expected), atol=1e-13)

    def test_independent_direct_dft_partition_matches_each_band(self):
        for nfft in (7, 8):
            rate = 8 * nfft
            samples = np.array([.2, -.4, .1, .7, -.6, .9, -.3, .5])[:nfft]
            window = np.linspace(.3, 1.1, nfft)
            bands = [(0, 8), (8, 16), (16, rate/2)]
            result = band_power_dbfs(samples[:, None], rate, bands,
                                      nfft=nfft, hop=nfft, window=window)
            # Full signed-frequency DFT, no rFFT or one-sided weights.
            dft = np.exp(-2j*np.pi*np.outer(np.arange(nfft), np.arange(nfft))/nfft) @ (samples*window)
            signed_hz = np.array([k if k <= nfft//2 else k-nfft for k in range(nfft)]) * (rate/nfft)
            expected = []
            for index, (low, high) in enumerate(bands):
                selected = (np.abs(signed_hz) >= low) & (np.abs(signed_hz) < high)
                if index == len(bands)-1:
                    selected |= np.abs(signed_hz) == rate/2
                expected.append(np.sum(np.abs(dft[selected])**2) / (nfft*np.sum(window**2)))
            np.testing.assert_allclose(result['power'][0, :, 0], expected, atol=3e-16, rtol=1e-14)

    def test_dc_and_even_nyquist_have_unit_weights(self):
        nfft = 128
        dc = np.full(nfft, .25)
        nyquist = .5 * (-1.0)**np.arange(nfft)
        result = band_power_dbfs(np.column_stack([dc, nyquist]), 128,
                                [(0, 1), (1, 63), (63, 64)],
                                nfft=nfft, hop=nfft, window='boxcar')
        np.testing.assert_array_equal(result['power'][0], [[.25**2, 0], [0, 0], [0, .5**2]])
        self.assertAlmostEqual(result['levels_dbfs'][0, 0, 0], 20*np.log10(.25), places=13)
        self.assertAlmostEqual(result['levels_dbfs'][0, 2, 1], 20*np.log10(.5), places=13)
        self.assertEqual(result['metadata']['band_bin_counts'], [1, 62, 2])
        self.assertTrue(result['metadata']['final_band_includes_nyquist'])

    def test_hann_dc_and_nyquist_full_band_power(self):
        for sign in (np.ones(128), (-1.)**np.arange(128)):
            result = self.measure((.4*sign)[:, None], nfft=128, hop=128)
            self.assertAlmostEqual(result['power'][0, 0, 0], .4**2, places=15)

    def test_odd_highest_bin_is_doubled_and_no_nyquist_bin_exists(self):
        nfft = 127
        x = .6*np.cos(2*np.pi*(nfft//2)*np.arange(nfft)/nfft)
        result = band_power_dbfs(x[:, None], 127, [(0, 63), (63, 63.5)],
                                nfft=nfft, hop=nfft, window='boxcar')
        self.assertAlmostEqual(result['power'][0, 1, 0], .6**2/2, places=14)
        self.assertLess(result['power'][0, 0, 0], 1e-27)
        self.assertFalse(result['metadata']['nyquist_bin_present'])
        self.assertEqual(result['metadata']['band_bin_counts'], [63, 1])

    def test_coherent_nonlow_tone_measures_known_rms_not_peak(self):
        nfft = 4096
        rate = 48000
        frequency = 193 * rate/nfft
        x = tone(time_axis(rate, 3*nfft), frequency, 1.)
        result = band_power_dbfs(x[:, None], rate, [(frequency-2*rate/nfft, frequency+2*rate/nfft)],
                                nfft=nfft, hop=nfft)
        np.testing.assert_allclose(result['power'], .5, atol=1e-14, rtol=0)
        np.testing.assert_allclose(result['levels_dbfs'], -3.010299956639812, atol=1e-12, rtol=0)

    def test_half_open_bands_gaps_empty_bands_and_excluded_nyquist(self):
        nfft = 32
        x = np.cos(2*np.pi*4*np.arange(nfft)/nfft)
        result = band_power_dbfs(x[:, None], 32, [(0, 4), (4, 5), (5.1, 5.2), (6, 15)],
                                nfft=nfft, hop=nfft, window='boxcar')
        self.assertLess(result['power'][0, 0, 0], 1e-30)
        self.assertAlmostEqual(result['power'][0, 1, 0], .5, places=15)
        self.assertEqual(result['power'][0, 2, 0], 0)
        self.assertEqual(result['metadata']['band_bin_counts'], [4, 1, 0, 9])
        self.assertFalse(result['metadata']['final_band_includes_nyquist'])
        nyquist = band_power_dbfs(((-1.)**np.arange(32))[:, None], 32, [(0, 15)],
                                 nfft=32, hop=32, window='boxcar')
        self.assertEqual(nyquist['power'][0, 0, 0], 0)

    def test_levels_scale_without_peak_normalization_or_channel_aggregation(self):
        nfft = 256
        x = np.sin(2*np.pi*21*np.arange(2*nfft)/nfft)
        audio = np.column_stack([x, -x, np.zeros_like(x)])
        before = audio.copy()
        normal = self.measure(audio, nfft=nfft)
        quiet = self.measure(audio*1e-4, nfft=nfft)
        loud = self.measure(audio*2, nfft=nfft)
        np.testing.assert_allclose(quiet['levels_dbfs'][:, :, :2]-normal['levels_dbfs'][:, :, :2], -80, atol=2e-14)
        np.testing.assert_allclose(loud['levels_dbfs'][:, :, :2]-normal['levels_dbfs'][:, :, :2], 20*np.log10(2), atol=2e-14)
        np.testing.assert_array_equal(normal['power'][:, :, 0], normal['power'][:, :, 1])
        np.testing.assert_array_equal(normal['zero_power'][:, :, 2], True)
        np.testing.assert_array_equal(audio, before)
        self.assertEqual(normal['power'].shape, (3, 1, 3))

    def test_zero_floor_and_strict_absolute_mask(self):
        audio = np.column_stack([np.zeros(32), np.full(32, 1e-4), np.full(32, 1.001e-4)])
        result = band_power_dbfs(audio, 32, [(0, 16)], nfft=32, hop=32,
                                window='boxcar', floor_dbfs=-100)
        np.testing.assert_array_equal(result['zero_power'], [[[True, False, False]]])
        np.testing.assert_array_equal(result['floored'], [[[True, False, False]]])
        np.testing.assert_array_equal(result['levels_dbfs'] > -80, [[[False, False, True]]])
        self.assertEqual(result['levels_dbfs'][0, 0, 0], -100)
        self.assertEqual(result['levels_dbfs'][0, 0, 1], -80)
        # A nonzero signal below the floor is retained in unfloored power.
        tiny = self.measure(np.full((256, 1), 1e-20), floor_dbfs=-100)
        self.assertGreater(tiny['power'][0, 0, 0], 0)
        self.assertTrue(tiny['floored'][0, 0, 0])
        self.assertFalse(tiny['zero_power'][0, 0, 0])
        equality = self.measure(np.ones((256, 1)), floor_dbfs=0, window='boxcar')
        self.assertFalse(equality['floored'][0, 0, 0])

    def test_frame_support_drop_policy_and_no_implicit_padding(self):
        result = self.measure(np.ones((16, 2)), nfft=8, hop=3)
        np.testing.assert_array_equal(result['frame_start_samples'], [0, 3, 6])
        np.testing.assert_array_equal(result['frame_stop_samples'], [8, 11, 14])
        np.testing.assert_array_equal(result['frame_center_samples'], [3.5, 6.5, 9.5])
        np.testing.assert_array_equal(result['frame_center_seconds'], np.array([3.5, 6.5, 9.5])/48000)
        self.assertEqual(result['metadata']['trailing_unframed_samples'], 2)
        for samples in (0, 1, 7):
            short = self.measure(np.ones((samples, 2)), nfft=8, hop=3)
            for key in ('power', 'levels_dbfs', 'zero_power', 'floored'):
                self.assertEqual(short[key].shape, (0, 1, 2))
            self.assertEqual(short['metadata']['trailing_unframed_samples'], samples)
        gap = self.measure(np.ones((27, 1)), nfft=8, hop=10)
        np.testing.assert_array_equal(gap['frame_start_samples'], [0, 10])
        self.assertEqual(gap['metadata']['gap_samples_between_frames'], 2)
        self.assertEqual(gap['metadata']['trailing_unframed_samples'], 9)

    def test_custom_window_scale_cancels_and_metadata_is_json_safe(self):
        audio = normal_noise(.1, (32, 1), seed=15)
        window = np.linspace(-.5, 1, 32)
        before = window.copy()
        first = self.measure(audio, nfft=32, hop=32, window=window)
        second = self.measure(audio, nfft=32, hop=32, window=window*7)
        np.testing.assert_allclose(first['power'], second['power'], rtol=3e-16)
        np.testing.assert_array_equal(window, before)
        metadata = json.loads(json.dumps(first['metadata'], allow_nan=False))
        self.assertEqual(metadata['window']['values'], window.tolist())
        self.assertEqual(metadata['normalization_denominator'], 32*np.sum(window**2))
        self.assertEqual(metadata['output_layout'], ['frame', 'band', 'channel'])
        self.assertFalse(metadata['file_peak_normalization'])
        self.assertEqual(metadata['padding'], 'none')

    def test_invalid_audio_shape_type_and_nonfinite_rejected(self):
        for audio in (np.zeros(32), np.zeros((32, 0)), np.zeros((32, 2, 1)),
                      np.ones((32, 1))*1j, [['x']], [[True]], [[np.nan]], [[np.inf]]):
            with self.subTest(audio=str(audio)[:40]), self.assertRaises(ValueError):
                self.measure(audio, nfft=8, hop=4)

    def test_invalid_windows_rejected(self):
        for window in ('hanning', [], [1, 2], np.ones((8, 1)), np.zeros(8),
                       np.full(8, np.inf), np.ones(8)*1j, np.full(8, 1e300)):
            with self.subTest(window=str(window)), self.assertRaises(ValueError):
                self.measure(np.zeros((32, 1)), nfft=8, hop=4, window=window)

    def test_invalid_rate_fft_hop_floor_and_bands_rejected(self):
        defaults = {'sample_rate': 48000, 'bands': [(0, 24000)], 'nfft': 8, 'hop': 4}
        cases = [dict(sample_rate=value) for value in (0, -1, True, np.nan, np.inf, '48000', 10**1000)]
        cases += [dict(nfft=value) for value in (0, 1, -1, 4.5, True)]
        cases += [dict(hop=value) for value in (0, -1, 4.5, True)]
        cases += [dict(floor_dbfs=value) for value in (np.nan, np.inf, -4000, 4000, True)]
        cases += [dict(bands=value) for value in ([], [0, 24000], [(0, 24001)], [(-1, 2)],
                    [(1, 1)], [(2, 1)], [(0, 5), (4, 6)], [(4, 6), (0, 3)],
                    [(0, np.inf)], [(0, np.nan)], [(0, 1j)] )]
        for options in cases:
            with self.subTest(options=options), self.assertRaises(ValueError):
                band_power_dbfs(np.zeros((32, 1)), **{**defaults, **options})

    def test_arithmetic_overflow_is_not_returned_as_finite_measurement(self):
        with self.assertRaises(ValueError):
            self.measure(np.full((256, 1), 1e300))
        for rate in (5e-324, 1e-308):
            with self.assertRaises(ValueError):
                band_power_dbfs(np.zeros((256, 1)), rate, [(0, rate/2)], nfft=256, hop=128)

    def test_new_module_is_lazy_and_metrics_alias_is_same_api(self):
        self.assertIs(metrics_band_power_dbfs, band_power_dbfs)
        env = dict(os.environ, PYTHONPATH=str(Path(__file__).resolve().parents[1]/'src'),
                   PYTHONDONTWRITEBYTECODE='1')
        result = subprocess.run([sys.executable, '-S', '-c',
            "import sys; import dsp_lab.spectral; "
            "assert not {'numpy', 'scipy', 'mido', 'pedalboard'} & sys.modules.keys()"],
            env=env, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_historical_band_energy_contract_remains_distinct(self):
        nfft = 1024
        audio = np.sin(2*np.pi*64*np.arange(4*nfft)/nfft)[:, None]
        legacy = band_energy_db(audio, 48000, [0, 24001], nperseg=nfft,
                                noverlap=0, power_floor=1e-30)
        # This archived SciPy spectrum scale is deliberately not called dBFS.
        self.assertAlmostEqual(float(legacy[0, 0, 2]), -4.25968732272281, places=11)
        normalized = self.measure(audio, nfft=nfft, hop=nfft)
        self.assertAlmostEqual(float(normalized['levels_dbfs'][0, 0, 0]), -3.010299956639812, places=11)


if __name__ == '__main__':
    unittest.main()
