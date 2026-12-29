"""Independent exact rational oracle for the five-product signed24 section."""
from fractions import Fraction
from itertools import product
import random
import subprocess
import tempfile
import unittest
import shutil
import test_runtime_fixed_filters as first
ROOT = first.ROOT


@unittest.skipUnless(shutil.which(first.CXX), "C++17 compiler unavailable")
class RuntimeFixedSecondOrder(unittest.TestCase):
    compile = first.RuntimeFixedFilters.compile
    def test_second_order_fraction_oracle(self):
        rng = random.Random(418)
        lo, hi = -(2**23), 2**23 - 1
        rows, expected = [], []

        def add(c, x, s):
            y = min(hi, max(lo, round(Fraction(sum(a*b for a,b in zip(c, (x,*s))), 2**22))))
            state = (x, s[0], y, s[2])
            rows.append(" ".join(map(str, (*c, x, *s))))
            expected.append((y, *state))
            return state

        # Every operand at either signed24 extreme (1024 combinations).
        for words in product((lo, hi), repeat=10):
            add(words[:5], words[5], words[6:])
        # Ties in each of the five product lanes; both signs and parities.
        for lane in range(5):
            c = [0]*5; c[lane] = 2**21
            for v in range(-33, 34):
                terms = [0]*5; terms[lane] = v
                add(c, terms[0], terms[1:])
        for x in (lo,lo+1,hi-1,hi):
            for h in (-1,1):
                add((2**22,2**21,0,0,0),x,(h,0,0,0))
        # Cancellation requires summing before rounding and before saturation.
        for x in range(-33,34):
            add((2**21,2**21,-2**21,2**21,-2**21), x, (x,x,x,x))
        for _ in range(20000):
            w = [rng.randint(lo,hi) for _ in range(10)]
            add(w[:5],w[5],w[6:])
        # Recirculation of saturated output; coefficient changes, explicit
        # nonzero reset boundaries, interleaved independent channel histories.
        states = [(11,-13,17,-19),(-23,29,-31,37)]
        for i in range(8192):
            channel = i % 2
            if i % 257 == 0:
                states[channel] = (0,0,0,0)
            c = [(2**21,0,0,2**21,0), (hi,lo,hi,lo,hi),
                 (0,2**22,0,0,0), (0,0,0,0,0)][i//47 % 4]
            states[channel] = add(c,rng.randint(lo,hi),states[channel])
        for flags in [(), ("-O2",), ("-fsanitize=undefined", "-fno-sanitize-recover=all"), ("-U__ARM_NEON",)]:
            with self.subTest(flags=flags), tempfile.TemporaryDirectory(prefix="second order ") as folder:
                binary = self.compile(folder, ROOT / "tests/cpp/runtime_fixed_second_order_test.cpp", flags)
                run = subprocess.run([str(binary)], input="\n".join(rows)+"\n",
                                     text=True,capture_output=True,timeout=60)
                self.assertEqual(run.returncode,0,run.stderr)
                self.assertEqual([tuple(map(int,line.split())) for line in run.stdout.splitlines()],expected)
