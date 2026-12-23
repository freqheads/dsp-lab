"""Independent rolling-periodicity contracts; no plugin, vendor data or audio I/O."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class RollingPitchContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix='rolling pitch contracts ')
        cls.binaries = {}
        source = Path(__file__).parent / 'cpp/runtime_pitch_test.cpp'
        for policy in ('off', 'fast'):
            binary = Path(cls.temporary.name) / ('pitch-' + policy)
            result = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-fno-fast-math', '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')),
                '-ffp-contract=' + policy, *include_flags(),
                str(source), '-o', str(binary)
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
                result = subprocess.run([str(binary), name], capture_output=True,
                                        text=True, timeout=60)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn(name + ' passed', result.stdout)

    def test_configuration_and_unwritten_history(self):
        self.run_contract('configuration')

    def test_explicit_batch_difference_and_yin_oracle_after_wrap(self):
        self.run_contract('oracle')

    def test_reset_rate_change_and_nonfinite_policy(self):
        self.run_contract('reset')

    def test_cadence_and_callback_partition_invariance(self):
        self.run_contract('cadence')

    def test_move_ownership_preserves_stream_and_leaves_source_safe(self):
        self.run_contract('moves')

    def test_pure_harmonic_missing_fundamental_and_octave_change(self):
        self.run_contract('signals')

    def test_long_cancellation_and_drift_witness(self):
        self.run_contract('drift')

    def test_prepared_processing_and_reset_do_not_allocate(self):
        self.run_contract('allocation')


if __name__ == '__main__':
    unittest.main()
