import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class CapturePCM(unittest.TestCase):
    def test_raw_planar_capture(self):
        with tempfile.TemporaryDirectory(prefix='planar Float32 capture ') as directory:
            binary=Path(directory)/'capture'
            argv=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic',
                  *shlex.split(os.environ.get('CXXFLAGS','')),'-I'+str(ROOT/'src/dsp_lab/include'),str(ROOT/'tests/cpp/capture_pcm_test.cpp'),'-o',str(binary)]
            built=subprocess.run(argv,capture_output=True,text=True,timeout=60);self.assertEqual(built.returncode,0,built.stdout+built.stderr)
            ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30);self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            self.assertIn('capture byte/partition/special-value contracts pass',ran.stdout)
