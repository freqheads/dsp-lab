"""Signed24/Q22 recurrence versus independent Python Fraction and integer oracles."""
from fractions import Fraction
import os
from pathlib import Path
import random
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "src/dsp_lab/include"
CXX = os.environ.get("CXX", "c++")


@unittest.skipUnless(shutil.which(CXX), "C++17 compiler unavailable")
class RuntimeFixedFilters(unittest.TestCase):
    def compile(self, folder, source, flags=()):
        binary = Path(folder) / "contracts"
        result = subprocess.run([
            CXX, "-std=c++17", "-O3", "-fno-fast-math", "-ffp-contract=off",
            "-Wall", "-Wextra", "-Werror", "-pedantic",
            *shlex.split(os.environ.get("CXXFLAGS", "")), *flags,
            "-I", str(INCLUDE), str(source), "-o", str(binary)],
            capture_output=True, text=True, timeout=180)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return binary

    def test_exact_fraction_oracle_and_native_contracts(self):
        random_words = random.Random(411)
        low, high = -8388608, 8388607
        rows, expected = [], []

        def add(c, x, state):
            value = Fraction(c[0] * x + c[1] * state[0] + c[2] * state[1], 2**22)
            y = min(high, max(low, round(value)))
            rows.append(" ".join(map(str, (*c, x, *state))))
            expected.append((y, x, y))
            return (x, y)

        # Positive/negative half-way cases with both even/odd neighbors.
        for x in range(-31, 32):
            add((2**21, 0, 0), x, (0, 0))
        # Halfway cases immediately adjacent to saturation boundaries.
        for x, history in [(high, 1), (high - 1, 1), (low, -1), (low + 1, -1)]:
            add((2**22, 2**21, 0), x, (history, 0))
        for b0 in (low, high):
            for b1 in (low, high):
                for feedback in (low, high):
                    for x in (low, high):
                        for x1 in (low, high):
                            for y1 in (low, high):
                                add((b0, b1, feedback), x, (x1, y1))
        for c in [(high, 0, 0), (low, 0, 0), (high, low, high)]:
            for x in [low, low + 1, high - 1, high]:
                for state in [(low, high), (high, low), (0, 0)]:
                    add(c, x, state)
        for _ in range(10000):
            words = [random_words.randint(low, high) for _ in range(6)]
            add(words[:3], words[3], words[4:])
        state = (0, 0)
        for i in range(4096):
            if i % 257 == 0:
                state = (0, 0)
            c = [(2**21, 0, 2**21), (high, low, high), (0, 0, 0)][i // 47 % 3]
            state = add(c, random_words.randint(low, high), state)
        for flags in [(), ("-O2",), ("-fsanitize=undefined", "-fno-sanitize-recover=all"), ("-U__ARM_NEON",)]:
            with self.subTest(flags=flags), tempfile.TemporaryDirectory(prefix="fixed filters ") as folder:
                binary = self.compile(folder, ROOT / "tests/cpp/runtime_fixed_filters_test.cpp", flags)
                run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                self.assertIn("fixed first-order contracts passed", run.stdout)
                run = subprocess.run([str(binary), "--stream"], input="\n".join(rows) + "\n",
                                     capture_output=True, text=True, timeout=60)
                self.assertEqual(run.returncode, 0, run.stderr)
                actual = [tuple(map(int, line.split())) for line in run.stdout.splitlines()]
                self.assertEqual(actual, expected)

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix="fixed filters example ") as folder:
            binary = self.compile(folder, ROOT / "examples/cpp_runtime_fixed_filters.cpp")
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, "4\n2\n1\n0\n")
