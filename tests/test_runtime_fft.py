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


def _output_location(offset):
    """Describe a byte in the probe's fixed scalar stream for failure output."""
    fixtures=('signed-zero','impulse','nonperiodic-sine-cosine',
              'normal-subnormal','rational-nonperiodic')
    paths=('forward','inverse-from-input','inverse-of-forward')
    for precision,width in (('float',4),('double',8)):
        for size in (2,4,32,128,2048):
            for fixture in fixtures:
                for path in paths:
                    count=size*2*width
                    if offset<count:
                        scalar,byte=divmod(offset,width)
                        sample,component=divmod(scalar,2)
                        return ('precision=%s size=%d fixture=%s path=%s '
                                'sample=%d component=%s scalar-byte=%d')%(
                            precision,size,fixture,path,sample,
                            ('real','imaginary')[component],byte)
                    offset-=count
    return 'outside expected output stream'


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
                # No tolerance or fitting: diagnostics identify the first exact
                # scalar-byte difference without dumping the entire stream.
                if outputs[0]!=outputs[1]:
                    first=next(index for index,(a,b) in enumerate(zip(*outputs)) if a!=b)
                    self.fail('FFT output differs at byte %d (%s): frozen=%s candidate=%s'%(
                        first,_output_location(first),
                        *(hashlib.sha256(output).hexdigest() for output in outputs)))


if __name__=='__main__':unittest.main()
