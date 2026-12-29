"""Exact rational floor contract: no consumer coefficient or firmware fixtures."""
from fractions import Fraction
from itertools import product
import math
import random
import shutil
import subprocess
import tempfile
import unittest
import test_runtime_fixed_filters as first

@unittest.skipUnless(shutil.which(first.CXX), "C++17 compiler unavailable")
class RuntimeFixedFloor(unittest.TestCase):
    compile = first.RuntimeFixedFilters.compile

    def test_fraction_floor(self):
        rng = random.Random(421)
        lo, hi = -(2**23), 2**23-1
        rows, expected = [], []
        def add(c,x,s):
            y = min(hi,max(lo,math.floor(Fraction(sum(a*b for a,b in zip(c,(x,*s))),2**22))))
            rows.append(" ".join(map(str,(*c,x,*s))))
            expected.append((y,x,y))
            return x,y
        for w in product((lo,hi),repeat=6):
            add(w[:3],w[3],w[4:])
        # Each lane: below/exact/above half and integer boundaries, both signs.
        for lane in range(3):
            for coefficient in (1,2**21-1,2**21,2**21+1,2**22-1,2**22):
                c=[0]*3;c[lane]=coefficient
                for v in range(-33,34):
                    terms=[0]*3;terms[lane]=v
                    add(c,terms[0],terms[1:])
        for x in (lo,lo+1,hi-1,hi):
            for h in (-1,1):add((2**22,2**21,0),x,(h,0))
        # Cancellation: no intermediate product rounding or saturation.
        for x in range(-33,34):add((hi,-hi,1),x,(x,x))
        for _ in range(20000):
            w=[rng.randint(lo,hi) for _ in range(6)]
            add(w[:3],w[3],w[4:])
        states=[(11,-13),(-17,19)]
        for i in range(8192):
            ch=i%2
            if i%257==0:states[ch]=(0,0)
            c=[(2**21,0,2**21),(hi,lo,hi),(0,2**22,0),(0,0,0)][i//47%4]
            states[ch]=add(c,rng.randint(lo,hi),states[ch])
        for flags in [(),('-O2',),('-fsanitize=undefined','-fno-sanitize-recover=all'),('-U__ARM_NEON',)]:
            with self.subTest(flags=flags),tempfile.TemporaryDirectory(prefix='fixed floor ') as folder:
                binary=self.compile(folder,first.ROOT/'tests/cpp/runtime_fixed_floor_test.cpp',flags)
                run=subprocess.run([str(binary)],input='\n'.join(rows)+'\n',capture_output=True,text=True,timeout=60)
                self.assertEqual(run.returncode,0,run.stderr)
                self.assertEqual([tuple(map(int,s.split())) for s in run.stdout.splitlines()],expected)
