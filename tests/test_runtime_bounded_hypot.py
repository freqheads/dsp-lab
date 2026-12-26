"""Opt-in normal-domain hypot: exact dyadic oracle, fallback and native FP scopes."""
import json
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
from fractions import Fraction
from dsp_lab.cpp import include_flags
ROOT=Path(__file__).resolve().parents[1]

def number(encoded):return struct.unpack('>d',int(encoded).to_bytes(8,'big'))[0]
def bits(value):return int.from_bytes(struct.pack('>d',value),'big')
def rounded_exact_hypot(x,y):
    """Exact input squares and squared-midpoint comparison, including ties."""
    exact=Fraction.from_float(x)**2+Fraction.from_float(y)**2
    z=math.sqrt(float(exact))
    if Fraction.from_float(z)**2==exact:return z
    if Fraction.from_float(z)**2>exact:
        hi=z;lo=math.nextafter(z,0.)
        while Fraction.from_float(lo)**2>exact:hi,lo=lo,math.nextafter(lo,0.)
    else:
        lo=z;hi=math.nextafter(z,math.inf)
        while Fraction.from_float(hi)**2<exact:lo,hi=hi,math.nextafter(hi,math.inf)
    midpoint=(Fraction.from_float(lo)+Fraction.from_float(hi))/2
    if exact<midpoint**2:return lo
    if exact>midpoint**2:return hi
    return lo if bits(lo)%2==0 else hi

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class BoundedHypotContracts(unittest.TestCase):
    def flags(self):
        flags=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-fno-fast-math','-Wall','-Wextra','-Werror','-pedantic',*shlex.split(os.environ.get('CXXFLAGS','')),*include_flags()]
        return flags
    def test_domain_fallback_fp_environment_and_independent_oracle(self):
        with tempfile.TemporaryDirectory(prefix='bounded hypot contracts ') as directory:
            for contraction in ('compiler-default','off'):
                with self.subTest(contraction=contraction):
                    binary=Path(directory)/contraction
                    flags=self.flags()+(['-ffp-contract=off'] if contraction=='off' else [])
                    p=subprocess.run([*flags,str(ROOT/'tests/cpp/runtime_bounded_hypot_test.cpp'),'-o',str(binary)],capture_output=True,text=True,timeout=90)
                    self.assertEqual(p.returncode,0,p.stdout+p.stderr)
                    ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
                    self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
                    result=json.loads(ran.stdout)
                    self.assertTrue(result['passed']);self.assertEqual(result['failures'],0)
                    self.assertGreater(result['fast_calls'],10000);self.assertGreater(result['fallback_calls'],100)
                    self.assertEqual(result['processing_allocations'],0);self.assertEqual(result['processing_frees'],0)
                    self.assertLessEqual(result['max_ulp_vs_std_hypot'],3)
                    observed=0
                    for xb,yb,got,library,used,fz in result['oracle_cases']:
                        if not used:continue
                        oracle=bits(rounded_exact_hypot(number(xb),number(yb)))
                        exact=Fraction.from_float(number(xb))**2+Fraction.from_float(number(yb))**2
                        computed_squared=Fraction.from_float(number(got))**2
                        u=Fraction(1,2**53)
                        self.assertGreaterEqual(computed_squared,(1-u)**4*exact)
                        self.assertLessEqual(computed_squared,(1+u)**4*exact)
                        self.assertLessEqual(abs(got-oracle),3,(xb,yb,got,oracle,fz))
                        observed+=1
                    self.assertGreater(observed,400)
                    if platform.machine().lower() in ('aarch64','arm64'):self.assertEqual(result['scopes'],2)
                    else:self.assertEqual(result['scopes'],1)
    def test_native_arm_hardware_arithmetic_and_literal_fallback(self):
        if platform.machine().lower() not in ('aarch64','arm64'):self.skipTest('native ARM64 assembly screen only')
        with tempfile.TemporaryDirectory(prefix='bounded hypot assembly ') as directory:
            asm=Path(directory)/'screen.s'
            p=subprocess.run([*self.flags(),'-S',str(ROOT/'tests/cpp/runtime_bounded_hypot_assembly.cpp'),'-o',str(asm)],capture_output=True,text=True,timeout=90)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            text=asm.read_text()
            self.assertIn('fsqrt',text);self.assertIn('fmadd',text);self.assertIn('hypot',text)
    def test_unsafe_compilation_is_rejected(self):
        code='#include <dsp_lab/runtime_bounded_hypot.hpp>\n'
        for flag in ('-ffast-math','-ffinite-math-only'):
            with self.subTest(flag=flag):
                p=subprocess.run([*self.flags(),flag,'-fsyntax-only','-x','c++','-'],input=code,capture_output=True,text=True,timeout=60)
                self.assertNotEqual(p.returncode,0);self.assertIn('bounded_normal_hypot_requires_no_fast_math_or_finite_only',p.stderr)
    def test_example(self):
        with tempfile.TemporaryDirectory(prefix='bounded hypot example ') as directory:
            binary=Path(directory)/'example'
            p=subprocess.run([*self.flags(),str(ROOT/'examples/cpp_bounded_hypot.cpp'),'-o',str(binary)],capture_output=True,text=True,timeout=90)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
            self.assertEqual(p.returncode,0,p.stdout+p.stderr)
            self.assertIn('5 1',p.stdout)
if __name__=='__main__':unittest.main()
