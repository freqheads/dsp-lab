"""Spatial spectrum-display smoothing without audio or host dependencies."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class UISpectrumNeighbors(unittest.TestCase):
    def compile_and_run(self, source):
        with tempfile.TemporaryDirectory(prefix='spectrum neighbor geometry ') as directory:
            binary = Path(directory) / 'neighbors'
            compiled = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')),
                *include_flags(), str(source), '-o', str(binary)
            ], capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            return subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout

    def test_spatial_kernels_boundaries_validation_aliasing_and_allocations(self):
        result = self.compile_and_run(ROOT / 'tests/cpp/ui_spectrum_test.cpp')
        self.assertIn('spatial spectrum neighbor contracts passed', result)

    def test_documented_power_example(self):
        result = self.compile_and_run(ROOT / 'examples/cpp_ui_spectrum.cpp')
        self.assertEqual(result.strip(), '0.0625 0.25 0.375 0.25 0.0625')


if __name__ == '__main__':
    unittest.main()
