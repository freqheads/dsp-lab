"""Behavioral checks for broad YIN, including ambiguity and no-pitch inputs."""
import json
import unittest

import numpy as np

from dsp_lab.pitch import yin_f0


class YinTests(unittest.TestCase):
    RATE = 48000

    def tone(self, frequency, *, seconds=.25, phase=.37):
        time = np.arange(round(seconds*self.RATE))/self.RATE
        return .2*np.sin(2*np.pi*frequency*time+phase)

    def analyze(self, source, **kwargs):
        return yin_f0(source, self.RATE, fmin=30, fmax=2200, **kwargs)

    def test_full_range_not_local_target_search_and_period_alternatives(self):
        for frequency in (30, 62.5, 125, 250, 500, 1373, 2200):
            with self.subTest(frequency=frequency):
                report = self.analyze(self.tone(frequency))
                self.assertTrue(report['voiced'])
                cents = 1200*np.log2(report['frequency_hz']/frequency)
                self.assertLess(abs(cents), 4)
                self.assertEqual(report['analysis']['min_lag_samples'], 22)
                self.assertEqual(report['analysis']['max_lag_samples'], 1600)
                self.assertGreater(report['confidence'], .99)
                json.dumps(report, allow_nan=False)
        report = self.analyze(self.tone(250))
        self.assertGreater(len(report['candidates']), 1)
        self.assertAlmostEqual(report['candidates'][1]['frequency_hz'], 125, delta=.01)

    def test_missing_fundamental_and_strong_second_harmonic(self):
        time = np.arange(12000)/self.RATE
        for source in (
                .2*np.sin(2*np.pi*250*time)+.15*np.sin(2*np.pi*375*time),
                .15*np.sin(2*np.pi*125*time)+.4*np.sin(2*np.pi*250*time)+
                .15*np.sin(2*np.pi*375*time)):
            report = self.analyze(source)
            self.assertTrue(report['voiced'])
            self.assertAlmostEqual(report['frequency_hz'], 125, delta=.05)

    def test_octave_error_remains_disclosed_by_other_minima(self):
        # Standard first-threshold YIN can prefer a dominant second harmonic.
        # Do not label confidence as octave certainty or silently target-correct it.
        time = np.arange(12000)/self.RATE
        source = .001*np.sin(2*np.pi*125*time)+.2*np.sin(2*np.pi*250*time)
        report = self.analyze(source)
        self.assertAlmostEqual(report['frequency_hz'], 250, delta=.1)
        self.assertTrue(any(abs(c['frequency_hz']-125) < .1 for c in report['candidates']))

    def test_noisy_voiced_signal_and_unvoiced_noise(self):
        rng = np.random.default_rng(9081)
        report = self.analyze(self.tone(187.5)+rng.normal(0,.004,12000))
        self.assertTrue(report['voiced'])
        self.assertAlmostEqual(report['frequency_hz'], 187.5, delta=.2)
        report = self.analyze(rng.normal(0,.1,12000))
        self.assertFalse(report['voiced'])
        self.assertEqual(report['reason'], 'no_threshold_minimum')
        self.assertIsNone(report['frequency_hz'])

    def test_silence_dc_and_floor_do_not_invent_pitch(self):
        for source in (np.zeros(12000), np.full(12000,.2), self.tone(250)*1e-7):
            report = self.analyze(source)
            self.assertFalse(report['voiced'])
            self.assertIsNone(report['frequency_hz'])
            json.dumps(report, allow_nan=False)
        self.assertEqual(self.analyze(np.zeros(12000))['reason'], 'below_rms_floor')

    def test_dc_at_all_lengths_and_near_dc_noise_are_unvoiced(self):
        for length in (3202,4096,8000,12000,24000,48000):
            for level in (.001,.01,.03,.1,.12345,.2,.3,.7,1.,2.,100.):
                with self.subTest(length=length,level=level):
                    report=self.analyze(np.full(length,level))
                    self.assertFalse(report['voiced'])
                    self.assertIsNone(report['frequency_hz'])
        rng=np.random.default_rng(90066)
        for dc,noise_level in ((.2,1e-9),(1.,1e-12),(100.,1e-12)):
            report=self.analyze(dc+rng.normal(0,noise_level,12000))
            self.assertFalse(report['voiced'])
            self.assertIsNone(report['frequency_hz'])

    def test_constant_offset_does_not_change_difference_or_raw_rms_semantics(self):
        source=self.tone(187.5)
        base=self.analyze(source)
        shifted=self.analyze(source+100.)
        self.assertAlmostEqual(shifted['frequency_hz'],187.5,delta=.1)
        self.assertAlmostEqual(shifted['frequency_hz'],base['frequency_hz'],delta=1e-8)
        np.testing.assert_allclose(shifted['difference'],base['difference'],atol=1e-7,rtol=1e-10)
        self.assertGreater(shifted['rms'],99.)

    def test_fixed_comparison_curve_matches_independent_direct_sums(self):
        source = np.random.default_rng(123).normal(0,.1,1000)
        report = yin_f0(source, 8000, fmin=100, fmax=1000)
        comparison = len(source)-81
        expected = np.array([np.sum((source[:comparison]-source[i:i+comparison])**2)
                             for i in range(82)])
        np.testing.assert_allclose(report['difference'], expected, atol=1e-12, rtol=1e-12)
        normalized = expected[1:]*np.arange(1,82)/np.cumsum(expected[1:])
        np.testing.assert_allclose(report['normalized_difference'][1:], normalized,
                                   atol=1e-12, rtol=1e-12)

    def test_channel_region_and_input_ownership(self):
        source = np.column_stack((self.tone(250), self.tone(375)))
        before = source.copy()
        left = self.analyze(source, start_frame=100, stop_frame=11000)
        right = self.analyze(source, start_frame=100, stop_frame=11000, channel=1)
        self.assertAlmostEqual(left['frequency_hz'], 250, delta=.05)
        self.assertAlmostEqual(right['frequency_hz'], 375, delta=.05)
        np.testing.assert_array_equal(source, before)
        self.assertEqual(left['analysis']['comparison_frames'], 9299)

    def test_rejects_malformed_or_short_inputs_and_nonfinite_settings(self):
        good = self.tone(250)
        cases = [([], {}), (good[:100], {}), (good.reshape(10,20,60), {}),
                 (np.zeros((12000,0)), {}), (good+1j, {}),
                 (np.full(12000,np.nan), {}), (np.full(12000,np.inf), {}),
                 (good, {'channel':1}), (good, {'channel':True}),
                 (good, {'start_frame':.5}), (good, {'stop_frame':len(good)+1}),
                 (good, {'start_frame':100,'stop_frame':50}),
                 (good, {'threshold':0}), (good, {'threshold':1}),
                 (good, {'threshold':np.nan}), (good, {'rms_floor':-1})]
        for source, options in cases:
            with self.subTest(options=options, shape=np.shape(source)):
                with self.assertRaises(ValueError):
                    self.analyze(source, **options)
        for rate, low, high in [(0,30,2200),(48000,0,2200),(48000,2200,30),
                                 (48000,30,24001),(48000,30,np.inf),
                                 (48000,5e-324,2200),(1e308,1.,1e307)]:
            with self.assertRaises(ValueError):
                yin_f0(good,rate,fmin=low,fmax=high)
        with self.assertRaises(ValueError):
            self.analyze(np.full(12000,1e200))


if __name__ == '__main__':
    unittest.main()
