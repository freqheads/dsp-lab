"""Compile the portable variation model including its negative controls."""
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
class AdaptiveRuntime(unittest.TestCase):
    def test_variation_bound_and_negative_controls(self):
        with tempfile.TemporaryDirectory(prefix='dsp-lab-adaptive-') as folder:
            binary = Path(folder)/'model'
            # Let the selected compiler and caller flags choose a coherent SDK.
            command = [os.environ.get('CXX', 'c++'),'-std=c++17','-O2','-ffp-contract=off',
                       *shlex.split(os.environ.get('CXXFLAGS', '')),
                       *include_flags(), str(ROOT/'examples/runtime_lti_variation_guard.cpp'),
                       '-o',str(binary)]
            built = subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            run = subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
