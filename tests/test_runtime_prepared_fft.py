"""Prepared prefix FFT correctness/ownership; no plugin or CPU claim."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class PreparedFFTContracts(unittest.TestCase):
    def test_prefix_fft_all_sizes_types_and_contraction_policies(self):
        source = Path(__file__).parent / 'cpp/runtime_prepared_fft_test.cpp'
        for policy in ('default', 'off', 'fast'):
            with self.subTest(contraction=policy), tempfile.TemporaryDirectory() as directory:
                binary = Path(directory) / 'prepared-fft'
                flags = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                         *shlex.split(os.environ.get('CXXFLAGS', '')), '-fno-fast-math']
                if policy != 'default':
                    flags.append('-ffp-contract=' + policy)
                built = subprocess.run([os.environ.get('CXX', 'c++'), *flags,
                    *include_flags(), str(source), '-o', str(binary)],
                    capture_output=True, text=True, timeout=90)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn('Prepared prefix FFT contracts passed', result.stdout)
                self.assertEqual(result.stdout.count('fixed_exact_cases='), 18)


if __name__ == '__main__':
    unittest.main()
