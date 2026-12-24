"""Separate retained-sample precision from delay coordinate arithmetic."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class RuntimeDelayStorage(unittest.TestCase):
    def check_contracts(self,extra=()):
        with tempfile.TemporaryDirectory(prefix='wide fractional delay ') as directory:
            binary=Path(directory)/'contract'
            argv=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic',
                  *shlex.split(os.environ.get('CXXFLAGS','')),*extra,'-I'+str(ROOT/'src/dsp_lab/include'),
                  str(ROOT/'tests/cpp/runtime_delay_storage_test.cpp'),'-o',str(binary)]
            build=subprocess.run(argv,capture_output=True,text=True,timeout=90)
            self.assertEqual(build.returncode,0,build.stdout+build.stderr)
            run=subprocess.run([str(binary)],capture_output=True,text=True,timeout=90)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
            self.assertIn('delay storage contracts pass',run.stdout)
    def test_production_arithmetic(self):self.check_contracts()
    def test_separate_arithmetic(self):self.check_contracts(('-ffp-contract=off',))
    def test_sanitized(self):self.check_contracts(('-fsanitize=address,undefined','-fno-omit-frame-pointer'))
