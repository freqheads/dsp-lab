"""Synthetic bounded crossing-period evidence; no plugins or audio I/O."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class CrossingPeriodContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix='crossing period contracts ')
        cls.binaries = {}
        source = Path(__file__).parent / 'cpp/runtime_period_hints_test.cpp'
        for policy in ('off', 'fast'):
            binary = Path(cls.temporary.name) / ('period-hints-' + policy)
            result = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-fno-fast-math', '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')),
                '-ffp-contract=' + policy, *include_flags(), str(source), '-o', str(binary)
            ], capture_output=True, text=True, timeout=60)
            if result.returncode:
                cls.temporary.cleanup()
                raise AssertionError(policy + ': ' + result.stdout + result.stderr)
            cls.binaries[policy] = binary

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def run_contract(self, name):
        for policy, binary in self.binaries.items():
            with self.subTest(contraction=policy):
                result = subprocess.run([str(binary), name], capture_output=True, text=True, timeout=60)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(name + ' passed', result.stdout)

    def test_configuration_bounds_and_disabled_verification(self):
        self.run_contract('configuration')

    def test_fractional_crossing_timing_and_observed_history(self):
        self.run_contract('timing')

    def test_sine_period_adaptive_history_phase_dc_level_and_polarity(self):
        self.run_contract('signals')

    def test_harmonic_missing_fundamental_and_noise_ambiguity_is_visible(self):
        self.run_contract('ambiguity')

    def test_wrapped_fractional_waveform_comparison_matches_independent_oracle(self):
        self.run_contract('oracle')

    def test_reset_rate_change_nonfinite_and_expiration(self):
        self.run_contract('reset')

    def test_callback_partition_does_not_change_any_result(self):
        self.run_contract('callbacks')

    def test_prepared_processing_reset_and_queries_do_not_allocate(self):
        self.run_contract('allocation')


if __name__ == '__main__':
    unittest.main()
