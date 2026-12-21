"""Image-free scalar widget reference geometry and the runnable example."""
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
class UIScalarWidgets(unittest.TestCase):
    def compile_and_run(self, source):
        with tempfile.TemporaryDirectory(prefix='scalar widget geometry ') as directory:
            binary = Path(directory) / 'geometry'
            result = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')),
                *include_flags(), str(source), '-o', str(binary)
            ], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            return subprocess.run([str(binary)], check=True, capture_output=True, text=True).stdout

    def test_pixel_rounding_bounds_degenerate_inputs_and_no_allocation(self):
        result = self.compile_and_run(ROOT / 'tests/cpp/ui_scalar_widgets_test.cpp')
        self.assertIn('scalar widget geometry contracts passed', result)

    def test_documented_example(self):
        result = self.compile_and_run(ROOT / 'examples/cpp_ui_scalar_widgets.cpp')
        self.assertEqual(result.splitlines(), ['cap 0 74 5 3', 'bar 2 77 5 25'])


if __name__ == '__main__':
    unittest.main()
