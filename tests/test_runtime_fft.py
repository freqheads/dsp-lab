"""Exact unfitted portable FFT regression; no CPU or complete-consumer claim."""
import hashlib
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')), 'C++17 compiler unavailable')
class RuntimeFFT(unittest.TestCase):
    def test_stride_preserves_frozen_combined_fft_bytes(self):
        source=Path(__file__).parent/'cpp/runtime_fft_test.cpp'
        # Five sizes, five fixtures, forward/fresh inverse/round trip,
        # explicit real+imag components, both float and double.
        expected_bytes=sum((2,4,32,128,2048))*5*3*2*(4+8)
        for contraction in ('default','off'):
            with self.subTest(contraction=contraction), tempfile.TemporaryDirectory() as d:
                flags=['-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic',
                       *shlex.split(os.environ.get('CXXFLAGS','')),
                       '-fno-fast-math']
                if contraction=='off':flags.append('-ffp-contract=off')
                outputs=[]
                for implementation in ('frozen','candidate'):
                    binary=Path(d)/implementation
                    defines=['-DDSP_LAB_FFT_FROZEN_REFERENCE'] if implementation=='frozen' else []
                    built=subprocess.run([os.environ.get('CXX','c++'),*flags,*defines,
                        *include_flags(),str(source),'-o',str(binary)],
                        capture_output=True,text=True,timeout=60)
                    self.assertEqual(built.returncode,0,built.stdout+built.stderr)
                    result=subprocess.run([str(binary)],capture_output=True,timeout=15)
                    self.assertEqual(result.returncode,0,result.stderr.decode(errors='replace'))
                    self.assertEqual(len(result.stdout),expected_bytes)
                    outputs.append(result.stdout)
                # Compare bytes directly; SHA256 is only a concise failure aid.
                self.assertTrue(outputs[0]==outputs[1],
                    'FFT output differs: frozen=%s candidate=%s'%tuple(
                        hashlib.sha256(output).hexdigest() for output in outputs))


if __name__=='__main__':unittest.main()
