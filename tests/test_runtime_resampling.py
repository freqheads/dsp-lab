"""Analytic and ownership contracts for the native prepared sinc reader."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class ResamplingRuntime(unittest.TestCase):
    def compile_and_run(self, source, contraction):
        with tempfile.TemporaryDirectory(prefix='Sinc reader contracts ') as folder:
            binary = Path(folder) / 'reader'
            built = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-ffp-contract=' + contraction, '-fno-fast-math',
                '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')), *include_flags(),
                str(source), '-o', str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            return ran.stdout

    def test_analytic_support_transactional_and_allocation_contracts(self):
        for contraction in ('off', 'fast'):
            with self.subTest(contraction=contraction):
                result = self.compile_and_run(Path(__file__).parent / 'cpp/runtime_resampling_test.cpp', contraction)
                self.assertIn('Windowed sinc reader contracts passed', result)

    def test_documented_example(self):
        result = self.compile_and_run(Path(__file__).resolve().parents[1] / 'examples/cpp_resampling.cpp', 'off')
        self.assertIn('sinc', result.lower())

if __name__ == '__main__':
    unittest.main()
