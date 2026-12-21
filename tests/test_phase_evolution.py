"""Synthetic qualification of phase measurements, not an audio-fidelity test."""
import json
import unittest

import numpy as np

from dsp_lab.metrics import phase_evolution


class PhaseEvolution(unittest.TestCase):
    rate = 48000

    def tone(self, frequency=375, phase=0, frames=48000, level=.25):
        time = np.arange(frames) / self.rate
        mono = level * np.cos(2 * np.pi * frequency * time + phase)
        return np.column_stack((mono, mono))

    def measure(self, audio, **changes):
        policy = dict(carrier_hz=375, band_hz=(365, 385), window_frames=4097,
                      hop_frames=512, channel=0, window='hann', amplitude_floor=1e-6)
        policy.update(changes)
        return phase_evolution(audio, self.rate, **policy)

    def rates(self, report):
        return np.array([r['phase_rate_hz'] for r in report['rows']
                         if r['phase_rate_hz'] is not None])

    def test_constant_phase_offset_preserves_raw_phase_but_not_rate_error(self):
        first = self.measure(self.tone())
        shifted = self.measure(self.tone(phase=1.7))
        for a, b in zip(first['rows'], shifted['rows']):
            difference = np.angle(np.exp(1j * (b['phase_radians'] - a['phase_radians'])))
            self.assertAlmostEqual(difference, 1.7, places=11)
            self.assertAlmostEqual(a['projection_amplitude'], .25, places=11)
        np.testing.assert_allclose(self.rates(first), 375, atol=1e-9, rtol=0)
        np.testing.assert_allclose(self.rates(shifted), self.rates(first), atol=1e-9, rtol=0)
        self.assertAlmostEqual(first['rows'][1]['period_frames'], 128, places=9)
        self.assertIsNone(first['rows'][0]['phase_rate_hz'])
        self.assertEqual(first['normalization'], 'none')
        self.assertEqual(first['alignment'], 'none')

    def test_detune_causes_accumulated_phase_growth_without_fitting(self):
        report = self.measure(self.tone(376.5))
        np.testing.assert_allclose(self.rates(report), 376.5, atol=.0002, rtol=0)
        first, last = report['rows'][0], report['rows'][-1]
        expected = 2 * np.pi * 1.5 * (last['center_seconds'] - first['center_seconds'])
        self.assertAlmostEqual(last['accumulated_principal_residual_radians'], expected,
                               delta=1e-5)
        phases = [r['residual_phase_radians'] for r in report['rows']]
        self.assertGreater(np.max(np.abs(np.diff(phases))), 6)
        increments = [r['residual_phase_increment_radians'] for r in report['rows'][1:]]
        self.assertLess(max(abs(x) for x in increments), .11)

    def test_known_linear_drift_retains_changing_phase_rate(self):
        time = np.arange(96000) / self.rate
        mono = .25 * np.cos(2 * np.pi * (375 * time + .5 * time * time))
        report = self.measure(np.column_stack((mono, mono)))
        for previous, row in zip(report['rows'], report['rows'][1:]):
            expected = 375 + (previous['center_seconds'] + row['center_seconds']) / 2
            self.assertAlmostEqual(row['phase_rate_hz'], expected, delta=.001)
        self.assertGreater(self.rates(report)[-1] - self.rates(report)[0], 1.8)

    def test_true_phase_reset_is_preserved_not_automatically_repaired(self):
        frames = 16384
        time = np.arange(frames) / self.rate
        phase = np.where(np.arange(frames) < 8192, 0, 1.2)
        mono = .25 * np.cos(2 * np.pi * 750 * time + phase)
        report = self.measure(np.column_stack((mono, mono)), carrier_hz=750,
                              band_hz=(730, 770), window_frames=257)
        jumps = [r for r in report['rows'] if r['residual_phase_increment_radians'] is not None
                 and abs(r['residual_phase_increment_radians']) > .1]
        self.assertEqual(len(jumps), 1)
        self.assertAlmostEqual(jumps[0]['residual_phase_increment_radians'], 1.2, places=10)
        self.assertAlmostEqual(jumps[0]['phase_rate_hz'], 750 + 1.2 * 48000 / (2*np.pi*512),
                               places=8)
        self.assertIn('not instantaneous', report['phase_rate_policy'])

    def test_greater_than_pi_per_hop_is_explicitly_ambiguous(self):
        report = self.measure(self.tone(3150), carrier_hz=3000,
                              band_hz=(2800, 3300), window_frames=321)
        self.assertFalse(report['declared_band_within_principal_interval'])
        self.assertEqual(report['residual_hop_nyquist_hz'], 46.875)
        self.assertEqual(report['aliased_rate_spacing_hz'], 93.75)
        for row in report['rows'][1:]:
            # The true +150 Hz advance aliases to -37.5 Hz at this hop.
            self.assertAlmostEqual(row['principal_frequency_hz'], 2962.5, places=8)
            self.assertIsNone(row['phase_rate_hz'])
            self.assertIsNone(row['period_frames'])
            self.assertIsNotNone(row['phase_radians'])

    def test_band_at_hop_nyquist_is_not_claimed_unambiguous(self):
        report = self.measure(self.tone(), band_hz=(328.125, 421.875))
        self.assertFalse(report['declared_band_within_principal_interval'])
        self.assertEqual(len(self.rates(report)), 0)

    def test_declared_bound_does_not_certify_actual_alias_absence(self):
        carrier = 4488.28125
        first_frequency = carrier + 23.4375
        other_frequency = first_frequency + 48000 / 512
        policy = dict(carrier_hz=carrier, band_hz=(4460, 4520), window_frames=513)
        first = self.measure(self.tone(first_frequency), **policy)
        aliased = self.measure(self.tone(other_frequency, phase=-np.pi), **policy)
        self.assertTrue(first['declared_band_within_principal_interval'])
        self.assertTrue(aliased['declared_band_within_principal_interval'])
        # The second signal violates the asserted band. Its sampled carrier
        # phases alias onto the first signal's increments, so this API cannot
        # establish actual in-band support from that assertion alone.
        np.testing.assert_allclose(self.rates(first), self.rates(aliased), atol=.0001, rtol=0)
        np.testing.assert_allclose(self.rates(aliased), first_frequency, atol=.0001, rtol=0)
        self.assertGreater(other_frequency, policy['band_hz'][1])
        for row in aliased['rows']:
            self.assertAlmostEqual(row['projection_amplitude'],
                                   abs(complex(row['projection_real'], row['projection_imag'])),
                                   places=14)

    def test_rate_outside_declared_bound_is_reported_not_clamped(self):
        report = self.measure(self.tone(376.5), band_hz=(374, 376))
        self.assertTrue(report['declared_band_within_principal_interval'])
        for row in report['rows'][1:]:
            self.assertFalse(row['principal_rate_in_declared_band'])
            self.assertGreater(row['principal_frequency_hz'], 376)
            self.assertIsNone(row['phase_rate_hz'])

    def test_silence_dc_and_low_projection_do_not_invent_phase_or_zero_hz(self):
        for audio in (np.zeros((48000, 2)), np.full((48000, 2), .4), self.tone(level=1e-8)):
            report = self.measure(audio)
            for row in report['rows']:
                for key in ('phase_radians', 'residual_phase_radians', 'phase_rate_hz',
                            'principal_frequency_hz', 'period_frames', 'segment'):
                    self.assertIsNone(row[key])
            json.dumps(report, allow_nan=False)

    def test_gap_breaks_phase_chain_without_bridging_silence(self):
        audio = self.tone(750, frames=24576)
        audio[8192:16384] = 0
        report = self.measure(audio, carrier_hz=750, band_hz=(730, 770), window_frames=257)
        segments = {r['segment'] for r in report['rows'] if r['segment'] is not None}
        self.assertEqual(segments, {0, 1})
        first_after = next(r for r in report['rows'] if r['segment'] == 1)
        self.assertIsNone(first_after['residual_phase_increment_radians'])
        self.assertIsNone(first_after['phase_rate_hz'])
        self.assertEqual(first_after['accumulated_principal_residual_radians'], 0)

    def test_channel_region_and_incomplete_tail_are_explicit_without_mutation(self):
        audio = self.tone()
        audio[:, 1] = self.tone(376.5)[:, 0]
        original = audio.copy()
        report = self.measure(audio, channel=1, start_frame=123, stop_frame=44001)
        np.testing.assert_allclose(self.rates(report), 376.5, atol=.0002, rtol=0)
        self.assertEqual(report['region'], [123, 44001])
        self.assertEqual(report['rows'][0]['center_frame'], 2171)
        self.assertEqual(report['excluded_tail_frames'],
                         44001 - report['rows'][-1]['stop_frame'])
        np.testing.assert_array_equal(audio, original)

    def test_boxcar_and_one_complete_window(self):
        report = self.measure(self.tone(frames=4096), window='boxcar', window_frames=4096)
        self.assertEqual(len(report['rows']), 1)
        self.assertAlmostEqual(report['rows'][0]['projection_amplitude'], .25, places=12)
        self.assertIsNone(report['rows'][0]['phase_rate_hz'])

    def test_invalid_audio_geometry_and_policy(self):
        audio = self.tone()
        for invalid in (audio[:, 0], audio[:15], np.empty((48000, 0)), audio * np.nan,
                        audio.astype(complex), np.array(1)):
            with self.subTest(shape=np.shape(invalid)), self.assertRaises(ValueError):
                self.measure(invalid)
        for changes in ({'channel': -1}, {'channel': 2}, {'channel': True},
                        {'window_frames': 0}, {'window_frames': 16.0},
                        {'hop_frames': 0}, {'hop_frames': True}, {'window': 'auto'},
                        {'amplitude_floor': 0}, {'amplitude_floor': float('nan')},
                        {'carrier_hz': 0}, {'carrier_hz': float('inf')},
                        {'band_hz': (375, 400)}, {'band_hz': (100, 24000)},
                        {'band_hz': (400, 300)}, {'band_hz': (1,)},
                        {'band_hz': (1, 2, 3)}, {'band_hz': None},
                        {'start_frame': -1}, {'start_frame': True},
                        {'stop_frame': 48001}, {'stop_frame': 1}):
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                self.measure(audio, **changes)


if __name__ == '__main__':
    unittest.main()
