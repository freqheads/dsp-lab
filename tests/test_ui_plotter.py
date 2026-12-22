"""Portable scalar UI geometry and its documented C++17 example."""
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
class UIPlotterGeometry(unittest.TestCase):
    def compile_and_run(self, source):
        with tempfile.TemporaryDirectory(prefix='scalar plotter geometry ') as directory:
            binary = Path(directory) / 'geometry'
            compiled = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')),
                *include_flags(), str(source), '-o', str(binary)
            ], capture_output=True, text=True)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            return subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout

    def test_geometry_bounds_directions_invalid_inputs_and_no_allocations(self):
        result = self.compile_and_run(ROOT / 'tests/cpp/ui_plotter_test.cpp')
        self.assertIn('scalar Plotter geometry contracts passed', result)

    def test_documented_example_coordinates(self):
        result = self.compile_and_run(ROOT / 'examples/cpp_ui_plotter.cpp')
        self.assertEqual(result.splitlines(), ['line 0 75 12 75', 'fill 0 75 12 25'])


if __name__ == '__main__':
    unittest.main()
