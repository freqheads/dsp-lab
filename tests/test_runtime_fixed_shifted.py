"""Independent exact-rational oracle for explicit feedforward shift/rounding."""
from fractions import Fraction
from itertools import product
import math
import random
import shutil
import subprocess
import tempfile
import unittest
import test_runtime_fixed_filters as common

@unittest.skipUnless(shutil.which(common.CXX), 'C++17 compiler unavailable')
class RuntimeFixedShifted(unittest.TestCase):
    compile=common.RuntimeFixedFilters.compile

    def test_fraction_oracle(self):
        rng=random.Random(59725);lo,hi=-(2**23),2**23-1
        rows=[];expected=[]
        def add(shift,floor,c,x,s):
            ff=c[0]*x+c[1]*s[0]+c[2]*s[1]
            value=Fraction(ff*2**shift+c[3]*s[2]+c[4]*s[3],2**22)
            y=min(hi,max(lo,math.floor(value) if floor else round(value)))
            rows.append(' '.join(map(str,(shift,int(floor),*c,x,*s))))
            out=(y,x,s[0],y,s[2]);expected.append(out)
            return out[1:]
        for shift in (0,1,5,12):
            for floor in (False,True):
                for values in product((lo,hi),repeat=10):add(shift,floor,values[:5],values[5],values[6:])
                for tap in range(5):
                    for x in range(-17,18):
                        c=[0]*5;c[tap]=2**(21-shift) if tap<3 else 2**21
                        state=[0]*4;value=0
                        if tap==0:value=x
                        else:state[tap-1]=x
                        add(shift,floor,c,value,state)
                for _ in range(2048):
                    values=[rng.randint(lo,hi) for _ in range(10)]
                    add(shift,floor,values[:5],values[5],values[6:])
                # Equal feedforward terms cancel before scaling; feedback does not.
                for x in range(-17,18):add(shift,floor,(hi,-hi,0,1,-1),x,(x,0,1,0))
        states=[(11,-13,17,-19),(-23,29,-31,37)]
        for i in range(8192):
            lane=i%2
            if i%257==0:states[lane]=(0,0,0,0)
            c=[(65536,32768,-16384,1048576,-524288),(hi,lo,hi,lo,hi),(0,0,0,0,0)][i//47%3]
            states[lane]=add((0,1,5,12)[i//19%4],bool(i%3),c,rng.randint(lo,hi),states[lane])
        for flags in [(),('-O2',),('-fsanitize=undefined','-fno-sanitize-recover=all'),('-U__ARM_NEON',)]:
            with self.subTest(flags=flags),tempfile.TemporaryDirectory(prefix='fixed shifted ') as folder:
                binary=self.compile(folder,common.ROOT/'tests/cpp/runtime_fixed_shifted_test.cpp',flags)
                run=subprocess.run([str(binary)],input='\n'.join(rows)+'\n',capture_output=True,text=True,timeout=60)
                self.assertEqual(run.returncode,0,run.stdout+run.stderr)
                self.assertEqual([tuple(map(int,row.split())) for row in run.stdout.splitlines()],expected)
