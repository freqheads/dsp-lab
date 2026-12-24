"""Supplied-phase source projections retain scaling and ambiguity evidence."""
from dataclasses import FrozenInstanceError
from pathlib import Path
import subprocess
import sys
import unittest

import numpy as np

from dsp_lab.metrics import (harmonic_components, harmonic_levels,
                             harmonic_trajectory_projection)


class HarmonicTrajectory(unittest.TestCase):
    def setUp(self):
        self.rate = 48000
        self.time = np.arange(19200)/self.rate

    @staticmethod
    def family(phase):
        coefficients = np.array([.3*np.exp(.2j), .12*np.exp(-.7j), .04*np.exp(.9j)])
        samples = sum(np.real(c*np.exp(2j*np.pi*h*phase))
                      for h, c in enumerate(coefficients, 1))
        return np.column_stack([samples, .5*samples]), coefficients

    def project(self, audio, phase, **kwargs):
        return harmonic_trajectory_projection(audio, phase, self.rate,
            **{'harmonic_indices': (1, 2, 3), **kwargs})

    def test_stationary_hann_matches_historical_levels(self):
        phase = 250*self.time
        audio, _ = self.family(phase)
        for start, stop, channel in ((0, 19200, 0), (133, 18001, 1)):
            result = self.project(audio, phase, start_frame=start,
                                  stop_frame=stop, channel=channel)
            old = harmonic_levels(audio, 250, self.rate, start_frame=start,
                stop_frame=stop, channel=channel, max_harmonics=3)
            # Same symmetric Hann, float64; only exponential ordering differs.
            np.testing.assert_allclose(20*np.log10(result.magnitudes), old,
                                       atol=1e-10, rtol=0)
            window = np.hanning(stop-start)
            np.testing.assert_allclose(result.components,
                np.asarray(result.complex_sums)*2/window.sum(), atol=0, rtol=0)
            np.testing.assert_allclose(result.powers,
                np.asarray(result.magnitudes)**2/2, atol=0, rtol=0)
            self.assertEqual(result.window_sum, window.sum())
            self.assertEqual(result.window_sum_squares, np.sum(window*window))
            self.assertEqual(result.coherent_gain, window.sum()/len(window))
            self.assertEqual(result.effective_frames, window.sum()**2/np.sum(window*window))

    def test_existing_hann_arithmetic_is_unchanged(self):
        audio, _ = self.family(250*self.time)
        selected = audio[133:18001, 0]
        time = np.arange(len(selected))/self.rate
        window = np.hanning(len(selected))
        original = []
        for h in range(1, 4):
            projection = np.sum(selected*window*np.exp(-2j*np.pi*250*h*time))
            amplitude = 2*abs(projection)/window.sum()
            original.append(float(20*np.log10(max(float(amplitude), 1e-12))))
        self.assertEqual(harmonic_levels(audio, 250, self.rate, start_frame=133,
            stop_frame=18001, max_harmonics=3), original)

    def test_glide_and_vibrato_follow_continuous_known_phase(self):
        trajectories = (180*self.time+450*self.time**2,
            300*self.time+12/(2*np.pi*6)*np.sin(2*np.pi*6*self.time))
        for phase in trajectories:
            audio, coefficients = self.family(phase)
            result = self.project(audio, phase)
            np.testing.assert_allclose(result.components, coefficients, atol=2e-6, rtol=0)
            self.assertGreater(result.phase_span_cycles, 70)
            self.assertLess(result.max_basis_leakage, 1e-5)
            self.assertEqual(result.basis_rank, 7)
            self.assertLess(result.condition_number, 1.001)
            expected_hz = np.diff(phase)*self.rate
            self.assertEqual(result.step_frequency_range_hz,
                             (min(expected_hz), max(expected_hz)))

    def test_signed_gram_predicts_dc_images_and_cross_harmonic_leakage(self):
        phase = .17+.002*np.arange(91)+.000001*np.arange(91)**2
        audio, coefficients = self.family(phase)
        audio += .13
        result = self.project(audio, phase)
        gram = np.asarray(result.basis_gram)
        signed_coefficients = np.r_[.26, coefficients, coefficients.conj()]
        np.testing.assert_allclose(result.components, gram[1:4]@signed_coefficients,
                                   atol=3e-16, rtol=1e-14)
        np.testing.assert_allclose(gram, gram.conj().T, atol=2e-15, rtol=0)
        np.testing.assert_allclose(np.diag(gram), 1, atol=2e-15, rtol=0)
        np.testing.assert_allclose(result.image_leakage,
                                   np.abs(gram[np.arange(1, 4), np.arange(4, 7)]))
        self.assertGreater(result.max_basis_leakage, .1)

    def test_wrong_trajectory_and_absent_family_are_negative_controls(self):
        phase = 180*self.time+450*self.time**2
        audio, _ = self.family(phase)
        correct = self.project(audio, phase)
        wrong = self.project(audio, 1.17*phase)
        absent = self.project(audio, phase, harmonic_indices=(4, 5, 6))
        self.assertGreater(correct.magnitudes[0], .29)
        self.assertLess(max(wrong.magnitudes), .01)
        self.assertLess(max(absent.magnitudes), 2e-6)
        # A supplied subharmonic still captures real bands at even indices;
        # projection cannot select or certify which fundamental is correct.
        subharmonic = self.project(audio, phase/2, harmonic_indices=(2, 4, 6))
        np.testing.assert_array_equal(subharmonic.components, correct.components)

    def test_phase_origin_region_and_order_remain_caller_supplied(self):
        phase = .21+250*self.time
        audio, _ = self.family(phase)
        options = {'start_frame': 601, 'stop_frame': 18001,
                   'harmonic_indices': (3, 1), 'window': 'rectangular'}
        result = self.project(audio, phase, **options)
        shifted = self.project(audio, phase+.125, **options)
        expected_rotation = np.exp(-2j*np.pi*np.array([3, 1])*.125)
        np.testing.assert_allclose(shifted.components,
            np.asarray(result.components)*expected_rotation, atol=1e-14, rtol=0)
        np.testing.assert_allclose(shifted.magnitudes, result.magnitudes,
                                   atol=1e-14, rtol=0)
        self.assertEqual(result.signed_harmonics, (0, 3, 1, -3, -1))
        stationary = harmonic_components(audio, 250, self.rate,
            start_frame=601, stop_frame=18001, max_harmonics=3)
        np.testing.assert_allclose(result.components,
            stationary[[2, 0]]*np.exp(-2j*np.pi*np.array([3, 1])*.21),
            atol=1e-13, rtol=0)

    def test_insufficient_phase_support_is_reported_without_a_fit(self):
        phase = .001*np.arange(3)
        audio = np.cos(2*np.pi*phase)[:, None]
        result = self.project(audio, phase, harmonic_indices=(1,))
        self.assertEqual(result.basis_rank, 1)
        self.assertIsNone(result.condition_number)
        self.assertAlmostEqual(result.max_basis_leakage, 1)
        self.assertAlmostEqual(result.image_leakage[0], 1)
        self.assertGreater(result.magnitudes[0], 1.99)
        silent = self.project(np.zeros((3, 1)), phase, harmonic_indices=(1,))
        self.assertEqual(silent.magnitudes, (0.,))
        self.assertEqual(silent.powers, (0.,))

    def test_inputs_are_unchanged_and_result_has_no_array_ownership(self):
        phase = 250*self.time
        audio, _ = self.family(phase)
        audio_before, phase_before = audio.copy(), phase.copy()
        result = self.project(audio, phase)
        np.testing.assert_array_equal(audio, audio_before)
        np.testing.assert_array_equal(phase, phase_before)
        saved = result.components
        audio[:] = 0
        phase[:] = 0
        self.assertEqual(result.components, saved)
        with self.assertRaises(FrozenInstanceError):
            result.frames = 5

    def test_invalid_shape_nonfinite_and_complex_inputs(self):
        phase = 250*self.time
        audio, _ = self.family(phase)
        for bad_audio, bad_phase in (
            (audio[:, 0], phase), (audio[:, :0], phase), (audio, phase[:-1]),
            (audio, phase[:, None]), (audio.astype(complex), phase),
            (audio, phase.astype(complex)), (audio*float('nan'), phase),
            (audio, np.full_like(phase, float('inf'))), ([], []),
            ([['1'], ['2'], ['3']], [0, .1, .2]),
        ):
            with self.subTest(shape=np.shape(bad_audio)), self.assertRaises(ValueError):
                self.project(bad_audio, bad_phase)

    def test_invalid_settings_bounds_and_phase_range(self):
        phase = 250*self.time
        audio, _ = self.family(phase)
        for options in (
            {'start_frame': -1}, {'start_frame': True}, {'stop_frame': 2},
            {'stop_frame': len(audio)+1}, {'stop_frame': 1.5}, {'channel': 2},
            {'channel': False}, {'harmonic_indices': ()}, {'harmonic_indices': (1, 1)},
            {'harmonic_indices': (0,)}, {'harmonic_indices': (-1,)},
            {'harmonic_indices': (True,)}, {'harmonic_indices': (1.5,)},
            {'harmonic_indices': None}, {'harmonic_indices': (96,)},
            {'window': 'periodic-hann'}, {'window': None},
        ):
            with self.subTest(options=options), self.assertRaises(ValueError):
                self.project(audio, phase, **options)
        for bad_phase in (phase[::-1], phase*0, phase % 1, .5*np.arange(len(phase))):
            with self.assertRaises(ValueError):
                self.project(audio, bad_phase)
        for rate in (0, -1, float('nan'), float('inf'), True, 'bad'):
            with self.assertRaises(ValueError):
                harmonic_trajectory_projection(audio, phase, rate, harmonic_indices=(1,))
        with self.assertRaises(ValueError):
            self.project(np.full_like(audio, 1e308), phase)

    def test_numpy_is_optional_until_a_metric_is_called(self):
        source = str(Path(__file__).resolve().parents[1]/'src')
        code = ('import sys; sys.path.insert(0, '+repr(source)+'); '
                "import dsp_lab.metrics; assert 'numpy' not in sys.modules")
        subprocess.run([sys.executable, '-S', '-c', code], check=True, capture_output=True)


if __name__ == '__main__':
    unittest.main()
