"""Raw56 rounding, actual full SR/RM/scaling, failure and allocation contracts."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CXX = os.environ.get('CXX', 'c++')


@unittest.skipUnless(shutil.which(CXX), 'C++17 compiler unavailable')
class RuntimeAccumulatorRounding(unittest.TestCase):
    def contracts(self, flags):
        with tempfile.TemporaryDirectory(prefix='runtime accumulator rounding ') as folder:
            binary = Path(folder) / 'contracts'
            env = dict(os.environ, TMPDIR=folder)
            command = [CXX, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                       *flags, '-I' + str(ROOT / 'src/dsp_lab/include'),
                       str(ROOT / 'tests/cpp/runtime_accumulator_rounding_test.cpp'), '-o', str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=60, env=env)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30, env=env)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn('PASS raw56 accumulator rounding contracts', run.stdout)

    def test_contracts(self):
        self.contracts(())

    def test_undefined_behavior_sanitizer(self):
        self.contracts(('-fsanitize=address,undefined', '-fno-sanitize-recover=all'))

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix='runtime accumulator rounding example ') as folder:
            binary = Path(folder) / 'example'
            env = dict(os.environ, TMPDIR=folder)
            command = [CXX, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                       '-I' + str(ROOT / 'src/dsp_lab/include'),
                       str(ROOT / 'examples/cpp_runtime_accumulator_rounding.cpp'), '-o', str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=60, env=env)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30, env=env)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, '0 1000000\n')
