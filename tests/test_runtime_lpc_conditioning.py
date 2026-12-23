"""Optional coefficient conditioning; mathematical/API contracts only."""
from decimal import Decimal, localcontext
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class LpcBandwidthContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix='LPC bandwidth contracts ')
        cls.binaries = {}
        source = Path(__file__).parent / 'cpp/runtime_lpc_conditioning_test.cpp'
        for policy in ('off', 'fast'):
            binary = Path(cls.temporary.name) / ('conditioning-' + policy)
            built = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
                '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                '-fno-fast-math', '-ffp-contract=' + policy, *include_flags(),
                str(source), '-o', str(binary)
            ], capture_output=True, text=True, timeout=90)
            if built.returncode:
                cls.temporary.cleanup()
                raise AssertionError(policy + ': ' + built.stdout + built.stderr)
            cls.binaries[policy] = binary

    @classmethod
    def tearDownClass(cls):
        cls.temporary.cleanup()

    def test_factored_transfer_transactions_bounds_and_no_allocation(self):
        for policy, binary in self.binaries.items():
            with self.subTest(contraction=policy):
                ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                self.assertIn('LPC bandwidth independent contracts passed', ran.stdout)

    def test_independent_80digit_powers(self):
        cases = [
            ([(-1. if i % 2 else 1.) * (i + 1) / 7 for i in range(24)], gamma)
            for gamma in (.125, .8, .999, 1.)
        ] + [([1e300] * 24, 1e-20), ([1e-300] * 24, .125)]
        for policy, binary in self.binaries.items():
            for coefficients, gamma in cases:
                with self.subTest(contraction=policy, gamma=gamma, first=coefficients[0]):
                    data = f'{len(coefficients)} {gamma}\n' + ' '.join(map(str, coefficients)) + '\n'
                    ran = subprocess.run([str(binary), '--condition'], input=data,
                                         capture_output=True, text=True, timeout=60)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    actual = [float(value) for value in ran.stdout.split()]
                    with localcontext() as context:
                        context.prec = 80
                        expected = [1.] + [float(Decimal.from_float(a) * Decimal.from_float(gamma) ** k)
                                            for k, a in enumerate(coefficients, 1)]
                    self.assertEqual(len(actual), len(expected))
                    for value, target in zip(actual, expected):
                        self.assertAlmostEqual(value, target, delta=max(1e-323, abs(target) * 7e-15))

    def test_documented_example(self):
        source = Path(__file__).resolve().parents[1] / 'examples/cpp_lpc_conditioning.cpp'
        binary = Path(self.temporary.name) / 'conditioning-example'
        built = subprocess.run([
            os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
            '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
            '-fno-fast-math', '-ffp-contract=off', *include_flags(), str(source), '-o', str(binary)
        ], capture_output=True, text=True, timeout=60)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn('Expanded LPC order 2', ran.stdout)


if __name__ == '__main__':
    unittest.main()
