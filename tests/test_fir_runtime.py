import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import get_include


@unittest.skipUnless(shutil.which('c++'),'C++ compiler required')
class FirRuntime(unittest.TestCase):
    def test_portable_fir_contracts(self):
        source=Path(__file__).parent/'cpp/fir_test.cpp'
        with tempfile.TemporaryDirectory() as d:
            binary=Path(d)/'fir'
            cmd=['c++','-std=c++17','-O2','-ffp-contract=off','-fno-fast-math','-I'+str(get_include()),str(source),'-o',str(binary)]
            built=subprocess.run(cmd,capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stdout+built.stderr)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('PASS FIR',result.stdout)
