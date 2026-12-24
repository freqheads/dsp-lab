"""Compile the portable variation model including its negative controls."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]

@unittest.skipUnless(shutil.which('c++'), 'C++ compiler unavailable')
class AdaptiveRuntime(unittest.TestCase):
    def test_variation_bound_and_negative_controls(self):
        with tempfile.TemporaryDirectory(prefix='dsp-lab-adaptive-') as folder:
            binary = Path(folder)/'model'
            command = ['c++','-std=c++17','-O2','-ffp-contract=off',
                       *include_flags(), str(ROOT/'examples/runtime_lti_variation_guard.cpp'),
                       '-o',str(binary)]
            if os.sys.platform == 'darwin':
                command[1:1] = ['-isystem','/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            built = subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            run = subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
