"""Compile policy contracts with both portable and native two-lane arithmetic."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++ compiler unavailable')
class RuntimeCpuPolicies(unittest.TestCase):
    def test_arithmetic_domains_reset_and_fallback(self):
        with tempfile.TemporaryDirectory(prefix='cpu policy contracts ') as folder:
            for scalar in (False, True):
                with self.subTest(scalar=scalar):
                    binary = Path(folder)/('scalar' if scalar else 'vector')
                    flags = ['-DDSP_LAB_FORCE_SCALAR_PAIRS=1'] if scalar else []
                    subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                        '-ffp-contract=off', '-fno-fast-math', '-Wall', '-Wextra', '-Werror', '-pedantic',
                        *shlex.split(os.environ.get('CXXFLAGS', '')), *flags, *include_flags(),
                        str(ROOT/'tests/cpp/runtime_cpu_policies_test.cpp'), '-o', str(binary)],
                        check=True, capture_output=True, text=True)
                    result = subprocess.run([str(binary)], check=True, capture_output=True, text=True, timeout=30)
                    self.assertIn('CPU arithmetic policy contracts pass', result.stdout)
