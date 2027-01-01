"""Middle24 ALU logic, actual full SR, preservation and allocation contracts."""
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
class RuntimeAccumulatorLogic(unittest.TestCase):
    def contracts(self, flags):
        with tempfile.TemporaryDirectory(prefix='runtime accumulator logic ') as folder:
            binary = Path(folder) / 'contracts'
            env = dict(os.environ, TMPDIR=folder)
            command = [CXX, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                       *flags, '-I' + str(ROOT / 'src/dsp_lab/include'),
                       str(ROOT / 'tests/cpp/runtime_accumulator_logic_test.cpp'), '-o', str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=60, env=env)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30, env=env)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn('PASS raw56 accumulator logical contracts', run.stdout)

    def test_contracts(self):
        self.contracts(())

    def test_undefined_behavior_sanitizer(self):
        self.contracts(('-fsanitize=address,undefined', '-fno-sanitize-recover=all'))

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix='runtime accumulator logic example ') as folder:
            binary = Path(folder) / 'example'
            env = dict(os.environ, TMPDIR=folder)
            command = [CXX, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                       '-I' + str(ROOT / 'src/dsp_lab/include'),
                       str(ROOT / 'examples/cpp_runtime_accumulator_logic.cpp'), '-o', str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=60, env=env)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30, env=env)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, 'ab0b0000012345 8880f1\nab160000012345 8880f0\nab058000012345 8880f0\n')
