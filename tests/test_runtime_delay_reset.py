"""Logical reset is bit-equivalent to physical clear without touching storage."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class RuntimeDelayReset(unittest.TestCase):
    def contracts(self,extra=()):
        with tempfile.TemporaryDirectory(prefix='logical delay reset ') as directory:
            binary=Path(directory)/'contracts'
            argv=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic',
                  *shlex.split(os.environ.get('CXXFLAGS','')),*extra,'-I'+str(ROOT/'src/dsp_lab/include'),
                  str(ROOT/'tests/cpp/runtime_delay_reset_test.cpp'),'-o',str(binary)]
            built=subprocess.run(argv,text=True,capture_output=True,timeout=90)
            self.assertEqual(built.returncode,0,built.stdout+built.stderr)
            ran=subprocess.run([str(binary)],text=True,capture_output=True,timeout=90)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            self.assertIn('constant reset; no allocations',ran.stdout)
    def test_production(self):self.contracts()
    def test_uncontracted(self):self.contracts(('-ffp-contract=off',))
    def test_sanitized(self):self.contracts(('-fsanitize=address,undefined','-fno-omit-frame-pointer'))
