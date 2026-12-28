"""Optional normal-input exp: independent Decimal samples and fallback contracts."""
from decimal import Decimal, localcontext
import math
import os
from pathlib import Path
import platform
import shlex
import shutil
import struct
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags
ROOT=Path(__file__).resolve().parents[1]
def bits(x):return struct.unpack('>Q',struct.pack('>d',x))[0]
def value(x):return struct.unpack('>d',struct.pack('>Q',x))[0]

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class NormalExpContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='normal exp contracts ')
        cls.binaries={}
        for contraction in ('compiler-default','off'):
            binary=Path(cls.tmp.name)/contraction
            argv=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-fno-fast-math','-Wall','-Wextra','-Werror','-pedantic',*shlex.split(os.environ.get('CXXFLAGS',''))]
            if contraction!='compiler-default':argv+=['-ffp-contract='+contraction]
            built=subprocess.run([*argv,*include_flags(),str(ROOT/'tests/cpp/runtime_bounded_exp_test.cpp'),'-o',str(binary)],capture_output=True,text=True,timeout=90)
            if built.returncode:
                cls.tmp.cleanup();raise AssertionError(built.stdout+built.stderr)
            cls.binaries[contraction]=binary
    @classmethod
    def tearDownClass(cls):cls.tmp.cleanup()
    def test_domains_lifecycle_rounding_and_example(self):
        for binary in self.binaries.values():
            ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
            self.assertIn('Bounded normal exp contracts passed',ran.stdout)
        example=Path(self.tmp.name)/'example'
        built=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2','-fno-fast-math',*shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),str(ROOT/'examples/cpp_bounded_exp.cpp'),'-o',str(example)],capture_output=True,text=True,timeout=60)
        self.assertEqual(built.returncode,0,built.stdout+built.stderr)
        ran=subprocess.run([str(example)],capture_output=True,text=True,timeout=30)
        self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
    def test_decimal200_240_oracle_and_fallback_composition(self):
        points={bits(-64+i/8) for i in range(1025)}
        with localcontext() as ctx:
            ctx.prec=240
            ln2=Decimal(2).ln()
            for n in range(-92,93):
                x=float(n*ln2)
                points.update(bits(v) for v in (math.nextafter(x,-math.inf),x,math.nextafter(x,math.inf)))
        points.update((0,1,0x8000000000000000,0x8000000000000001,0x0010000000000000,0x8010000000000000,0x7ff0000000000000,0xfff0000000000000,0x7ff8000000000099,0x7ff0000000000099,0x4050000000000001,0xc050000000000001))
        # Explicitly exercise the small negative n=-1 reduction region and quiet normal inputs.
        for exponent in (-1022,-1000,-100,-53,-52,-20):
            for sign in (-1,1):points.add(bits(sign*math.ldexp(1.,exponent)))
        ordered=sorted(points,key=lambda u:(math.isnan(value(u)),value(u) if not math.isnan(value(u)) else 0,u))
        request=''.join(f'{u:016x}\n' for u in ordered)
        fz_modes=(0,1) if platform.machine().lower() in ('arm64','aarch64') else (0,)
        for degree,limit in ((9,Decimal('1.6e-8')),(11,Decimal('6e-11'))):
            for contraction,binary in self.binaries.items():
                records_by_fz=[]
                for fz in fz_modes:
                    ran=subprocess.run([str(binary),'--sample',str(degree),str(fz)],input=request,capture_output=True,text=True,timeout=30)
                    self.assertEqual(ran.returncode,0,ran.stderr)
                    lines=ran.stdout.splitlines()
                    if lines[0]=='environment 0':
                        self.skipTest('native normal-exp FP environment unsupported; rejection contracts still checked')
                    self.assertEqual(lines[0],'environment 1')
                    self.assertEqual(len(lines)-1,len(ordered))
                    records_by_fz.append(lines[1:])
                    previous=None
                    with localcontext() as ctx:
                        ctx.prec=240
                        for expected,line in zip(ordered,lines[1:]):
                            u,ok,out,composed=[int(t,16) for t in line.split()]
                            self.assertEqual(u,expected)
                            x=value(u);absolute=u&0x7fffffffffffffff
                            invalid=absolute>0x4050000000000000 or (0<absolute<0x0010000000000000)
                            if invalid:
                                self.assertFalse(ok);self.assertEqual(out,0x7ff8000000000099);continue
                            if not ok:self.assertEqual(out,0x7ff8000000000099)
                            y=value(composed)
                            self.assertTrue(math.isfinite(y) and y>0 and ((composed>>52)&0x7ff)!=0)
                            with localcontext() as low:
                                low.prec=200;truth200=Decimal.from_float(x).exp()
                            truth=Decimal.from_float(x).exp()
                            self.assertLessEqual(abs(truth-truth200)/truth,Decimal('1e-180'))
                            self.assertLessEqual(abs(Decimal.from_float(y)-truth),limit*truth)
                            if previous is not None:self.assertLessEqual(previous,y)
                            previous=y
                            if x==0:self.assertEqual(composed,bits(1.))
                if len(records_by_fz)==2:self.assertEqual(*records_by_fz)
if __name__=='__main__':unittest.main()
