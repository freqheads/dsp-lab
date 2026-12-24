"""Independent/calibration checks for explicit-support unfitted residual metrics."""
import json
import math
from pathlib import Path
import subprocess
import sys
import unittest

import numpy as np

from dsp_lab import quality
from dsp_lab.quality import windowed_residual_metrics


class WindowedResidualMetrics(unittest.TestCase):
    def measure(self, reference, candidate, supports=None, **settings):
        return windowed_residual_metrics(reference, candidate,
            supports=[(0, len(reference))] if supports is None else supports,
            normalization_floor=settings.pop('normalization_floor', 1e-4),
            level_floor=settings.pop('level_floor', 1e-12), **settings)

    @staticmethod
    def channel(report, support=0, channel=0):
        return report['supports'][support]['channels'][channel]

    @staticmethod
    def tone(frames=960):
        t = np.arange(frames, dtype=np.float64) / 48000
        return (.25 * np.sin(2*np.pi*1000*t))[:, None]

    def test_identity_preserves_raw_levels_and_ignores_raw_audio_derivative(self):
        reference = np.array([[-2., 1.5], [2., -1.5], [-2., 1.5], [2., -1.5]])
        report = self.measure(reference, reference)
        for channel, peak in enumerate((2., 1.5)):
            row = self.channel(report, channel=channel)
            for key in ('residual_rms_fs', 'nrms', 'max_abs_error_fs',
                        'residual_dc_fs', 'level_delta_db', 'peak_increase_fs',
                        'max_adjacent_residual_difference_fs', 'adjacent_residual_rms_fs'):
                self.assertEqual(row[key], 0.)
            self.assertEqual(row['reference_peak_fs'], peak)
            self.assertEqual(row['reference_rms_fs'], peak)
            self.assertEqual(row['reference_over_1fs_count'], 4)
            self.assertEqual(row['max_abs_error_frame'], 0)
            self.assertEqual(row['max_adjacent_residual_difference_frame'], 1)

    def test_plus_and_minus_point_two_db_gain_have_analytic_errors(self):
        reference = self.tone()
        for gain_db in (-.2, .2):
            gain = 10**(gain_db/20)
            row = self.channel(self.measure(reference, reference*gain))
            self.assertAlmostEqual(row['reference_rms_fs'], .25/math.sqrt(2), places=15)
            self.assertAlmostEqual(row['nrms'], abs(gain-1), places=15)
            self.assertAlmostEqual(row['residual_rms_fs'], .25/math.sqrt(2)*abs(gain-1), places=16)
            self.assertAlmostEqual(row['max_abs_error_fs'], .25*abs(gain-1), places=16)
            self.assertAlmostEqual(row['level_delta_db'], gain_db, places=13)
            self.assertGreater(abs(row['level_delta_db']), .05)

    def test_one_sample_delay_is_unfitted_and_detected(self):
        reference = self.tone()
        candidate = np.vstack([[[0.]], reference[:-1]])
        row = self.channel(self.measure(reference, candidate))
        expected = [float(c)-float(r) for r, c in zip(reference[:, 0], candidate[:, 0])]
        expected_rms = math.sqrt(math.fsum(x*x for x in expected)/len(expected))
        self.assertAlmostEqual(row['residual_rms_fs'], expected_rms, places=16)
        self.assertGreater(row['nrms'], .1)
        self.assertGreater(row['max_abs_error_fs'], .03)
        self.assertEqual(row['max_abs_error_frame'], max(range(len(expected)), key=lambda k: abs(expected[k])))

    def test_isolated_point_zero_two_fs_error_is_not_hidden_in_rms(self):
        reference = np.zeros((10000, 1))
        candidate = reference.copy()
        candidate[731, 0] = .02
        row = self.channel(self.measure(reference, candidate))
        self.assertEqual(row['max_abs_error_fs'], .02)
        self.assertEqual(row['max_abs_error_frame'], 731)
        self.assertAlmostEqual(row['residual_rms_fs'], .0002, places=18)
        self.assertEqual(row['max_adjacent_residual_difference_fs'], .02)
        self.assertEqual(row['max_adjacent_residual_difference_frame'], 731)

    def test_stereo_channels_are_never_pooled(self):
        reference = np.column_stack([self.tone()[:, 0], .5*self.tone()[:, 0]])
        candidate = reference.copy()
        candidate[300, 1] += .02
        report = self.measure(reference, candidate)
        left, right = self.channel(report), self.channel(report, channel=1)
        self.assertEqual(left['max_abs_error_fs'], 0.)
        self.assertEqual(left['nrms'], 0.)
        self.assertAlmostEqual(right['max_abs_error_fs'], .02, places=16)
        self.assertEqual(right['max_abs_error_frame'], 300)
        self.assertGreater(right['nrms'], 0.)

    def test_ten_ms_boundary_step_uses_right_frame_ownership(self):
        reference = np.zeros((960, 1))
        candidate = reference.copy()
        candidate[480:] = .02
        report = self.measure(reference, candidate, [(0, 480), (480, 960)])
        left, right = self.channel(report), self.channel(report, support=1)
        self.assertEqual(left['max_adjacent_residual_difference_fs'], 0.)
        self.assertEqual(right['max_adjacent_residual_difference_fs'], .02)
        self.assertEqual(right['max_adjacent_residual_difference_frame'], 480)
        self.assertAlmostEqual(right['adjacent_residual_rms_fs'], .02/math.sqrt(480), places=18)
        self.assertEqual(report['supports'][1]['adjacent_start_frame'], 480)
        self.assertEqual(report['supports'][1]['adjacent_stop_frame'], 960)
        self.assertEqual(report['supports'][1]['adjacent_predecessor_frame'], 479)
        # Differencing only the second support would incorrectly report zero.
        self.assertEqual(float(np.max(np.abs(np.diff(candidate[480:, 0])))), 0.)

    def test_boundary_impulse_is_owned_once_per_edge_in_partition(self):
        reference = np.zeros((960, 1))
        candidate = reference.copy()
        candidate[479] = .02
        report = self.measure(reference, candidate, [(0, 480), (480, 960)])
        self.assertEqual(self.channel(report)['max_adjacent_residual_difference_frame'], 479)
        self.assertEqual(self.channel(report, support=1)['max_adjacent_residual_difference_frame'], 480)
        self.assertEqual(sum(s['adjacent_frames'] for s in report['supports']), 959)

    def test_float32_is_converted_before_subtraction_and_differencing(self):
        reference = np.array([[2**24], [0], [0]], dtype=np.float32)
        candidate = np.array([[-1], [0], [0]], dtype=np.float32)
        row = self.channel(self.measure(reference, candidate))
        self.assertEqual(row['max_abs_error_fs'], 2**24+1)
        self.assertEqual(row['max_adjacent_residual_difference_fs'], 2**24+1)
        self.assertEqual(float(np.max(np.abs(candidate-reference))), 2**24)

    def test_independent_scalar_oracle_arbitrary_supports(self):
        rng = np.random.default_rng(71007)
        reference = rng.normal(0, .2, (57, 3)).astype(np.float32)
        candidate = (reference + rng.normal(0, .001, (57, 3))).astype(np.float32)
        bounds = [(9, 23), (0, 57), (56, 57), (9, 23)]
        report = self.measure(reference, candidate, bounds)
        for entry, (start, stop) in zip(report['supports'], bounds):
            for channel in range(3):
                row = entry['channels'][channel]
                r = [float(x) for x in reference[start:stop, channel]]
                c = [float(x) for x in candidate[start:stop, channel]]
                e = [y-x for x, y in zip(r, c)]
                erms = math.sqrt(math.fsum(x*x for x in e)/len(e))
                rrms = math.sqrt(math.fsum(x*x for x in r)/len(r))
                self.assertAlmostEqual(row['reference_rms_fs'], rrms, delta=4*np.spacing(rrms))
                self.assertAlmostEqual(row['residual_rms_fs'], erms, places=18)
                self.assertAlmostEqual(row['nrms'], erms/max(rrms, 1e-4), places=17)
                self.assertAlmostEqual(row['reference_dc_fs'], math.fsum(r)/len(r), places=16)
                self.assertAlmostEqual(row['residual_dc_fs'], math.fsum(e)/len(e), places=18)
                first = max(range(len(e)), key=lambda k: abs(e[k]))
                self.assertEqual(row['max_abs_error_frame'], start+first)
                edge_frames = list(range(max(start, 1), stop))
                all_e = [float(candidate[k, channel])-float(reference[k, channel]) for k in range(57)]
                de = [all_e[k]-all_e[k-1] for k in edge_frames]
                worst = max(range(len(de)), key=lambda k: abs(de[k]))
                self.assertEqual(row['max_adjacent_residual_difference_frame'], edge_frames[worst])
                self.assertEqual(row['max_adjacent_residual_difference_fs'], abs(de[worst]))

    def test_support_order_duplicates_partial_and_single_frame_are_exact(self):
        reference = np.arange(11)[:, None]
        report = self.measure(reference, reference, [(8, 11), (0, 1), (2, 3), (8, 11)])
        self.assertEqual([(s['start_frame'], s['stop_frame']) for s in report['supports']],
                         [(8, 11), (0, 1), (2, 3), (8, 11)])
        self.assertEqual(report['supports'][0], report['supports'][3])
        self.assertEqual(report['supports'][1]['adjacent_frames'], 0)
        self.assertIsNone(self.channel(report, support=1)['max_adjacent_residual_difference_frame'])
        self.assertEqual(report['supports'][2]['adjacent_frames'], 1)
        self.assertEqual(self.channel(report, support=2)['max_adjacent_residual_difference_frame'], 2)
        self.assertEqual(self.channel(report)['reference_over_1fs_count'], 3)

    def test_floor_is_only_in_report_ratios_and_levels(self):
        reference = np.full((4, 1), 1e-8)
        candidate = np.full((4, 1), 2e-8)
        row = self.channel(self.measure(reference, candidate, normalization_floor=1e-4, level_floor=1e-7))
        self.assertEqual(row['reference_rms_fs'], 1e-8)
        self.assertEqual(row['candidate_rms_fs'], 2e-8)
        self.assertEqual(row['residual_rms_fs'], 1e-8)
        self.assertEqual(row['normalization_denominator_fs'], 1e-4)
        self.assertAlmostEqual(row['nrms'], 1e-4, places=18)
        self.assertEqual(row['level_delta_db'], 0.)
        self.assertEqual(row['reference_level_dbfs'], -140.)

    def test_quiet_arrays_and_json_are_finite(self):
        for reference, candidate in (
                (np.zeros((3, 2)), np.zeros((3, 2))),
                (np.zeros((3, 2)), np.full((3, 2), 1e-200)),
                (np.full((3, 2), 1e-200), np.full((3, 2), 2e-200))):
            report = self.measure(reference, candidate, [(0, 1), (1, 3), (0, 3)])
            json.dumps(report, allow_nan=False)
            row = self.channel(report, support=2)
            self.assertEqual(row['candidate_rms_fs'], candidate[0, 0])
        zero = self.channel(self.measure(np.zeros((3, 1)), np.zeros((3, 1))))
        self.assertEqual(zero['reference_level_dbfs'], -240.)
        self.assertEqual(zero['level_delta_db'], 0.)

    def test_large_finite_levels_do_not_overflow_squares_or_mean(self):
        reference = np.full((9, 2), 1e200)
        row = self.channel(self.measure(reference, reference))
        self.assertEqual(row['reference_rms_fs'], 1e200)
        self.assertEqual(row['reference_dc_fs'], 1e200)
        json.dumps(row, allow_nan=False)

    def test_inputs_unchanged_results_detached_and_integer_indices_accepted(self):
        reference = np.array([[1., -1.], [2., -2.]])
        candidate = reference + .001
        before_r, before_c = reference.copy(), candidate.copy()
        report = self.measure(reference, candidate, [(np.int64(0), np.int32(2))])
        np.testing.assert_array_equal(reference, before_r)
        np.testing.assert_array_equal(candidate, before_c)
        saved = json.dumps(report, allow_nan=False)
        reference[:] = 100
        candidate[:] = -100
        self.assertEqual(json.dumps(report, allow_nan=False), saved)

    def test_invalid_audio_rejected(self):
        valid = np.zeros((3, 1))
        invalid = ([], [0., 1., 2.], np.zeros((0, 1)), np.zeros((3, 0)),
                   np.zeros((3, 1, 1)), [[True], [False], [True]],
                   [['0'], ['1'], ['2']], np.zeros((3, 1), dtype=complex),
                   np.full((3, 1), np.nan), np.full((3, 1), np.inf),
                   np.full((3, 1), -np.inf), np.zeros((4, 1)),
                   np.array([[object()], [object()], [object()]], dtype=object))
        for bad in invalid:
            for reference, candidate in ((valid, bad), (bad, valid)):
                with self.subTest(shape=np.shape(bad)), self.assertRaises(ValueError):
                    self.measure(reference, candidate)
        with self.assertRaises(ValueError):
            self.measure([[1], [2, 3]], valid)

    def test_invalid_supports_rejected(self):
        valid = np.zeros((3, 1))
        invalid = (None, [], [0, 2], [(0,)], [(0, 2, 3)], [(0., 2)],
                   [(False, 2)], [(np.bool_(False), 2)], [(-1, 2)], [(0, 4)],
                   [(1, 1)], [(2, 1)], [(0, None)], [('0', 2)], 'ab')
        for supports in invalid:
            with self.subTest(supports=supports), self.assertRaises(ValueError):
                windowed_residual_metrics(valid, valid, supports=supports,
                    normalization_floor=1e-4, level_floor=1e-12)

    def test_invalid_floors_rejected(self):
        valid = np.zeros((3, 1))
        for key in ('normalization_floor', 'level_floor'):
            for bad in (0, -1, np.nan, np.inf, -np.inf, True, np.bool_(True),
                        '0.001', None, 1j, [1e-4], np.array([1e-4])):
                with self.subTest(key=key, bad=bad), self.assertRaises(ValueError):
                    self.measure(valid, valid, **{key: bad})

    def test_unrepresentable_residual_edges_and_ratio_raise_value_error(self):
        huge = np.finfo(np.float64).max
        for reference, candidate, options in (
                (np.full((2, 1), huge), np.full((2, 1), -huge), {}),
                (np.zeros((2, 1)), np.array([[huge], [-huge]]), {}),
                (np.zeros((2, 1)), np.ones((2, 1)), {'normalization_floor': 5e-324})):
            with self.assertRaises(ValueError):
                self.measure(reference, candidate, **options)

    def test_numpy_is_lazy_and_base_import_works_without_site_packages(self):
        module_path = str(Path(quality.__file__).resolve())
        code = ('import importlib.util, sys; spec=importlib.util.spec_from_file_location('
                "'quality_lazy_test', " + repr(module_path) + '); '
                'module=importlib.util.module_from_spec(spec); spec.loader.exec_module(module); '
                "assert 'numpy' not in sys.modules")
        subprocess.run([sys.executable, '-S', '-c', code], check=True, capture_output=True)


if __name__ == '__main__':
    unittest.main(verbosity=2)
