"""Exercise native-vector and scalar policies against independent lane recurrences."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags
ROOT=Path(__file__).resolve().parents[1]
@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++ compiler unavailable')
class RuntimePair(unittest.TestCase):
    def test_vector_and_scalar_arithmetic_and_fixed_points(self):
        with tempfile.TemporaryDirectory(prefix='pair contracts ') as folder:
            for scalar in [False,True]:
                binary=Path(folder)/('scalar' if scalar else 'vector')
                flags=['-DDSP_LAB_FORCE_SCALAR_PAIRS=1'] if scalar else []
                subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-ffp-contract=off',*shlex.split(os.environ.get('CXXFLAGS','')),*flags,*include_flags(),str(ROOT/'tests/cpp/runtime_pair_test.cpp'),'-o',str(binary)],check=True,capture_output=True,text=True)
                result=subprocess.run([str(binary)],check=True,capture_output=True,text=True,timeout=30)
                self.assertIn('exact zero-input certificates pass',result.stdout)
