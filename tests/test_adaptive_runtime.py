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
                selected = subprocess.run(['xcrun','--sdk','macosx','--show-sdk-path'],
                                          check=True,capture_output=True,text=True,timeout=30).stdout.strip()
                self.assertTrue(selected, 'xcrun returned an empty macOS SDK path')
                sdk = Path(selected)
                self.assertTrue(sdk.is_dir(), 'Selected macOS SDK is not a directory: '+selected)
                sdk_flags = ['-isysroot',str(sdk)]
                libcxx = sdk/'usr/include/c++/v1'
                if libcxx.is_dir():
                    sdk_flags += ['-isystem',str(libcxx)]
                command[1:1] = sdk_flags
            built = subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(built.returncode,0,built.stderr)
            run = subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(run.returncode,0,run.stdout+run.stderr)
