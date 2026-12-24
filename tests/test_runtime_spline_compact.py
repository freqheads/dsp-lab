"""Compact optional spline factors: independent integer RNE and frozen defaults."""
from fractions import Fraction
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]

def rne(value, precision):
    n, d = value.numerator, value.denominator
    exponent = n.bit_length() - d.bit_length()
    if Fraction(2) ** exponent > value:
        exponent -= 1
    shift = precision - 1 - exponent
    a, b = (n << shift, d) if shift >= 0 else (n, d << -shift)
    q, remainder = divmod(a, b)
    if 2 * remainder > b or (2 * remainder == b and q & 1):
        q += 1
    return Fraction(q, 2 ** shift) if shift >= 0 else Fraction(q * 2 ** -shift)

def binary_bits(value, precision):
    exponent = value.numerator.bit_length() - value.denominator.bit_length()
    if Fraction(2) ** exponent > value:
        exponent -= 1
    q = int(value / (Fraction(2) ** (exponent - precision + 1)))
    return ((exponent + (127 if precision == 24 else 1023)) << (precision - 1)) | (q - (1 << (precision - 1)))

class IndependentCompactRneFactors(unittest.TestCase):
    def test_fraction_oracle_for_committed_factors_and_stationary_tail(self):
        text = (ROOT / 'tests/cpp/runtime_spline_compact_expected.hpp').read_text()
        for precision, name, tail in ((24, 'float', 7), (53, 'double', 15)):
            body = text.split('expected_' + name, 1)[1].split('};', 1)[0]
            expected = [int(x, 16) for x in re.findall(r'0x([0-9a-f]+)', body)]
            reciprocal = Fraction(0)
            previous = None
            for index in range(1, 4094):
                denominator = rne(4 - reciprocal, precision)
                six = rne(6 / denominator, precision)
                new_reciprocal = rne(1 / denominator, precision)
                row = [binary_bits(v, precision) for v in (denominator, six, new_reciprocal)]
                if index <= tail + 1:
                    self.assertEqual(row, expected[(index - 1) * 3:index * 3])
                if index > tail:
                    self.assertEqual(row, previous)
                    self.assertEqual(reciprocal, new_reciprocal)
                previous, reciprocal = row, new_reciprocal

    def test_ordinary_method_bodies_and_layout_members_remain_literal(self):
        current = (ROOT / 'src/dsp_lab/include/dsp_lab/runtime_spline.hpp').read_text()
        original = (ROOT / 'tests/cpp/runtime_spline_dev21.hpp').read_text()
        def method(text, marker):
            start = text.index(marker)
            opening = text.index('{', start)
            depth = 1
            end = opening + 1
            while depth:
                depth += (text[end] == '{') - (text[end] == '}')
                end += 1
            return text[start:end]
        for marker in ('bool prepare(', 'bool evaluate(', 'void reset()', 'bool valid()',
                       'std::size_t size()', 'Float origin()', 'Float spacing()', 'Float end()'):
            self.assertEqual(method(current, marker), method(original, marker))
        self.assertEqual(current.rsplit('  private:', 1)[1], original.rsplit('  private:', 1)[1])

@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class CompactRneSplineNative(unittest.TestCase):
    def test_coefficients_lifecycle_default_compatibility_and_example(self):
        with tempfile.TemporaryDirectory(prefix='compact spline contracts ') as folder:
            for contraction in ('off', 'fast'):
                for source in ('tests/cpp/runtime_spline_compact_test.cpp', 'examples/cpp_spline_compact.cpp'):
                    binary = Path(folder) / (Path(source).stem + '-' + contraction)
                    built = subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                        '-fno-fast-math', '-ffp-contract=' + contraction, '-Wall', '-Wextra',
                        '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                        *include_flags(), str(ROOT / source), '-o', str(binary)],
                        capture_output=True, text=True, timeout=120)
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                    ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=90)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    self.assertIn('Compact RNE spline:' if source.startswith('examples/') else '"status":"pass"', ran.stdout)

if __name__ == '__main__':
    unittest.main()
