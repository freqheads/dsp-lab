"""Explicit experimental FFT-YIN arithmetic, setup and unavailable-RMS contracts."""
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

ROOT=Path(__file__).resolve().parents[1]
CXX=os.environ.get('CXX','c++')


@unittest.skipUnless(shutil.which(CXX),'C++17 compiler unavailable')
class FftYinContracts(unittest.TestCase):
    def flags(self):
        return [CXX,'-std=c++17','-O2','-fno-fast-math','-Wall','-Wextra','-Werror','-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS','')),*include_flags()]

    def test_curve_and_tracker_default_off_fp_scopes(self):
        with tempfile.TemporaryDirectory(prefix='experimental fft yin ') as directory:
            for stem in ('runtime_fft_yin_curve_test','runtime_fft_yin_test'):
                for contraction in ('compiler-default','off'):
                    with self.subTest(stem=stem,contraction=contraction):
                        binary=Path(directory)/(stem+'-'+contraction)
                        flags=self.flags()+(['-ffp-contract=off'] if contraction=='off' else [])
                        built=subprocess.run([*flags,str(ROOT/'tests/cpp'/(stem+'.cpp')),'-o',str(binary)],capture_output=True,text=True,timeout=60)
                        self.assertEqual(built.returncode,0,built.stdout+built.stderr)
                        ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
                        self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
                        rows=[json.loads(line) for line in ran.stdout.splitlines() if line.startswith('{')]
                        self.assertEqual(rows[-1]['failures'],0)
                        self.assertGreater(rows[-1]['checks'],1000)
                        self.assertEqual(rows[-1]['fp_scopes'],2 if platform.machine().lower() in ('arm64','aarch64') else 1)

    def test_complete_example(self):
        with tempfile.TemporaryDirectory(prefix='experimental fft yin example ') as directory:
            binary=Path(directory)/'example'
            built=subprocess.run([*self.flags(),str(ROOT/'examples/cpp_fft_yin.cpp'),'-o',str(binary)],capture_output=True,text=True,timeout=60)
            self.assertEqual(built.returncode,0,built.stdout+built.stderr)
            ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            self.assertEqual(ran.stdout.strip(),'1383 2 0.25')

    def test_unsafe_compensation_compilation_rejected(self):
        source='#include <dsp_lab/runtime_fft_yin.hpp>\n'
        for flag in ('-ffast-math','-ffinite-math-only'):
            with self.subTest(flag=flag):
                result=subprocess.run([*self.flags(),flag,'-fsyntax-only','-x','c++','-'],input=source,capture_output=True,text=True,timeout=30)
                self.assertNotEqual(result.returncode,0)
                self.assertIn('experimental_neumaier_requires_no_fast_math_or_finite_only',result.stderr)


if __name__=='__main__':unittest.main()
