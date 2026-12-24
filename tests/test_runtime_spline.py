"""Bounded uniform natural splines: independent numerical/API checks."""
from decimal import Decimal, localcontext
import os
from pathlib import Path
import random
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


def decimal_spline(values, origin, spacing, queries):
    """80-digit dense Gaussian elimination, independently of runtime Thomas."""
    with localcontext() as context:
        context.prec = 80
        D = Decimal.from_float
        y = list(map(D, values)); x0, h = D(origin), D(spacing); n = len(y)
        matrix = [[Decimal(0) for _ in range(n + 1)] for _ in range(n)]
        matrix[0][0] = matrix[n - 1][n - 1] = Decimal(1)
        for i in range(1, n - 1):
            matrix[i][i - 1], matrix[i][i], matrix[i][i + 1] = Decimal(1), Decimal(4), Decimal(1)
            matrix[i][-1] = 6 * (y[i + 1] - 2 * y[i] + y[i - 1])
        for i in range(n):
            divisor = matrix[i][i]
            matrix[i] = [value / divisor for value in matrix[i]]
            for k in range(n):
                if k != i:
                    factor = matrix[k][i]
                    matrix[k] = [a - factor * b for a, b in zip(matrix[k], matrix[i])]
        m = [row[-1] for row in matrix]
        result = []
        for x in queries:
            position = (D(x) - x0) / h
            index = min(n - 2, max(0, int(position)))
            b = position - index; a = 1 - b
            result.append([
                float(a * y[index] + b * y[index + 1] + ((a**3 - a) * m[index] + (b**3 - b) * m[index + 1]) / 6),
                float(((y[index + 1] - y[index]) + ((1 - 3 * a*a) * m[index] + (3 * b*b - 1) * m[index + 1]) / 6) / h),
                float((a * m[index] + b * m[index + 1]) / h / h),
            ])
        return result


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class UniformSplineContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix='Uniform spline contracts ')
        cls.binaries = {}
        cls.root = Path(__file__).resolve().parents[1]
        source = cls.root / 'tests/cpp/runtime_spline_test.cpp'
        for policy in ('off', 'fast'):
            binary = Path(cls.temporary.name) / ('spline-' + policy)
            built = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
                '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                '-fno-fast-math', '-ffp-contract=' + policy, *include_flags(), str(source), '-o', str(binary)
            ], capture_output=True, text=True, timeout=90)
            if built.returncode:
                cls.temporary.cleanup()
                raise AssertionError(policy + ': ' + built.stdout + built.stderr)
            cls.binaries[policy] = binary

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def sample(self, binary, values, origin, spacing, queries):
        source = f'{len(values)} {len(queries)} {origin!r} {spacing!r}\n'
        source += ' '.join(map(repr, values)) + '\n' + ' '.join(map(repr, queries)) + '\n'
        ran = subprocess.run([str(binary), '--sample'], input=source, capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        result = [list(map(float, row.split())) for row in ran.stdout.splitlines()]
        self.assertEqual(len(result), len(queries))
        return result

    def test_bounds_copy_failure_invalidation_continuity_and_no_allocation(self):
        for policy, binary in self.binaries.items():
            with self.subTest(contraction=policy):
                ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                self.assertIn('Uniform natural spline independent contracts passed', ran.stdout)

    def test_independent_80digit_dense_oracle(self):
        rng = random.Random(59059)
        cases = [([4., 10.], -3., 2.), ([0., 1., -1., 2., .5], -1.25, .125),
                 ([rng.uniform(-20, 5) for _ in range(12)], 1., 1.),
                 ([5.25] * 9, 2.25, .5)]
        for values, origin, spacing in cases:
            queries = [origin + (len(values) - 1) * spacing * i / 64 for i in range(65)]
            expected = decimal_spline(values, origin, spacing, queries)
            for policy, binary in self.binaries.items():
                with self.subTest(contraction=policy, count=len(values), origin=origin):
                    actual = self.sample(binary, values, origin, spacing, queries)
                    for row, wanted in zip(actual, expected):
                        for value, target in zip(row, wanted):
                            self.assertAlmostEqual(value, target, delta=3e-11 * max(1., abs(target)))

    def test_matches_scipy_natural_boundary(self):
        try:
            import numpy as np
            from scipy.interpolate import CubicSpline
        except ImportError:
            self.skipTest('SciPy analysis extra unavailable')
        rng = np.random.default_rng(590590)
        for count in (2, 3, 16, 64):
            origin, spacing = -2.5, .125
            values = rng.normal(size=count).tolist()
            queries = np.linspace(origin, origin + (count - 1) * spacing, 257).tolist()
            reference = CubicSpline(origin + spacing*np.arange(count), values, bc_type='natural')
            expected = np.stack([reference(queries, order) for order in range(3)], axis=1)
            for policy, binary in self.binaries.items():
                with self.subTest(contraction=policy, count=count):
                    actual = self.sample(binary, values, origin, spacing, queries)
                    np.testing.assert_allclose(actual, expected, rtol=3e-12, atol=3e-11)

    def test_documented_example(self):
        binary = Path(self.temporary.name) / 'spline-example'
        built = subprocess.run([
            os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
            '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
            '-fno-fast-math', '-ffp-contract=off', *include_flags(),
            str(self.root / 'examples/cpp_spline.cpp'), '-o', str(binary)
        ], capture_output=True, text=True, timeout=60)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn('Natural spline: 5 knots', ran.stdout)


if __name__ == '__main__':
    unittest.main()
