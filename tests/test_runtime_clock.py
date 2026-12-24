"""Exact rational timebase checks against Python's independent big integers."""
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
U64_MAX = 2**64 - 1
I64_MAX = 2**63 - 1
I64_MIN = -2**63
U32_MAX = 2**32 - 1


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "c++")), "C++17 compiler unavailable")
class RuntimeClock(unittest.TestCase):
    def compile(self, source, binary, flags=()):
        # Explicitly compile NEW source headers. The interpreter's installed
        # DSP Lab can be an older immutable pin and is not the API under test.
        command = [os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-g",
                   "-Wall", "-Wextra", "-Werror", "-pedantic",
                   *shlex.split(os.environ.get("CXXFLAGS", "")), *flags,
                   "-I" + str(INCLUDE), str(source), "-o", str(binary)]
        built = subprocess.run(command, capture_output=True, text=True, timeout=60)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)

    def contracts(self, flags=()):
        with tempfile.TemporaryDirectory(prefix="integer frame clock ") as folder:
            binary = Path(folder) / "contracts"
            self.compile(ROOT / "tests/cpp/runtime_clock_test.cpp", binary, flags)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("integer frame clock contracts passed", run.stdout)
            fixtures = self.oracle_fixtures()
            inputs = "".join(f"{s} {t} {f} {o}\n" for s, t, f, o in fixtures)
            run = subprocess.run([str(binary), "--oracle"], input=inputs,
                                 capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            rows = run.stdout.splitlines()
            self.assertEqual(len(rows), len(fixtures))
            for fixture, row in zip(fixtures, rows):
                source, target, frame, offset = fixture
                configured, ceiled, ceiling, located, center, fraction = row.split()
                configured, ceiled, ceiling, located, center = map(
                    int, (configured, ceiled, ceiling, located, center))
                fraction = float.fromhex(fraction)
                self.assertEqual(bool(configured), bool(source and target), fixture)
                expected_ceil = (frame * target + source - 1) // source if source and target else -1
                valid_ceil = 0 <= expected_ceil <= U64_MAX
                self.assertEqual(bool(ceiled), valid_ceil, fixture)
                self.assertEqual(ceiling, expected_ceil if valid_ceil else 917, fixture)
                if source and target:
                    whole, remainder = divmod((frame - offset) * target, source)
                    valid_location = I64_MIN <= whole <= I64_MAX
                else:
                    whole, remainder, valid_location = 0, 0, False
                self.assertEqual(bool(located), valid_location, fixture)
                self.assertEqual(center, whole if valid_location else 113, fixture)
                expected_fraction = float(Fraction(remainder, source)) if valid_location else .25
                self.assertEqual(fraction, expected_fraction, fixture)
                if valid_location:
                    self.assertGreaterEqual(fraction, 0., fixture)
                    self.assertLess(fraction, 1., fixture)

    @staticmethod
    def oracle_fixtures():
        fixtures = []
        rates = (1, 2, 3, 5, 7, 8000, 11025, 16000, 22050, 32000,
                 44100, 48000, 88200, 96000, 176400, 192000, U32_MAX - 1, U32_MAX)
        boundaries = (0, 1, 2, 119, 120, 121, 146, 147, 148,
                      2**32 - 1, 2**32, I64_MAX - 1, I64_MAX, I64_MAX + 1,
                      I64_MAX + 2, U64_MAX - 1, U64_MAX)
        for source in rates:
            for target in rates:
                for frame in boundaries:
                    for offset in (0, 1, 120, frame, U64_MAX):
                        fixtures.append((source, target, frame, offset))
                # Exact ceil overflow and signed-floor bounds, including
                # one-before/at/after each threshold with fractional residues.
                for endpoint in (I64_MAX, I64_MAX + 1, U64_MAX):
                    transition = endpoint * source // target
                    for distance in range(max(0, transition - 2), min(U64_MAX, transition + 2) + 1):
                        fixtures.extend(((source, target, distance, 0),
                                         (source, target, 0, distance)))
        for source, target in ((0, 0), (0, U32_MAX), (U32_MAX, 0)):
            for frame in boundaries:
                fixtures.append((source, target, frame, U64_MAX))
        rng = random.Random(0x5F52415445)
        for _ in range(20000):
            source, target = rng.randint(1, U32_MAX), rng.randint(1, U32_MAX)
            frame, offset = rng.getrandbits(64), rng.getrandbits(64)
            fixtures.append((source, target, frame, offset))
        return fixtures

    def test_exact_integer_oracle(self):
        self.contracts()

    def test_undefined_behavior_sanitizer(self):
        self.contracts(("-fsanitize=undefined", "-fno-sanitize-recover=all"))

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix="integer clock example ") as folder:
            binary = Path(folder) / "example"
            self.compile(ROOT / "examples/cpp_runtime_clock.cpp", binary)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, "event 160\nlocation -131 0.387755102041\n")
