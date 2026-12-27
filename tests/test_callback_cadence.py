"""Deterministic release schedules plus one tiny wall-clock correctness check."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class CallbackCadenceContract(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.scratch = tempfile.TemporaryDirectory(prefix='dsp-lab-cadence-')
        cls.addClassCleanup(cls.scratch.cleanup)
        cls.binary = Path(cls.scratch.name) / 'cadence-contract'
        source = Path(__file__).parent / 'cpp/callback_cadence_test.cpp'
        result = subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
            '-Wall', '-Wextra', '-Werror', '-pedantic',
            *shlex.split(os.environ.get('CXXFLAGS', '')), *include_flags(),
            str(source), '-o', str(cls.binary)], capture_output=True, text=True, timeout=30)
        if result.returncode:
            raise AssertionError(result.stdout + result.stderr)

    def test_absolute_releases_rebase_early_wakes_errors_and_allocations(self):
        result = subprocess.run([str(self.binary)], capture_output=True, text=True,
                                check=True, timeout=10)
        self.assertEqual(result.stdout.strip(), 'callback cadence deterministic contracts passed')

    def test_short_default_wait_is_correct_without_a_performance_claim(self):
        result = subprocess.run([str(self.binary), '--wall-smoke'], capture_output=True,
                                text=True, check=True, timeout=10)
        self.assertEqual(result.stdout.strip(), 'callback cadence wall-clock correctness smoke passed')


if __name__ == '__main__':
    unittest.main()
