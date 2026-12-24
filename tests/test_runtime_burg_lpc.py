"""Optional Burg analysis: synthetic mathematical/API contracts, no consumer claims."""
from decimal import Decimal, localcontext
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


def decimal_polynomial_oracle(samples, order, limit):
    """80-digit direct polynomial errors, without the runtime residual recurrence."""
    with localcontext() as context:
        context.prec = 80
        values = [Decimal.from_float(float(value)) for value in samples]
        bound = Decimal.from_float(float(limit))
        a = [Decimal(1)]
        error = sum(value * value for value in values) / len(values)
        for stage in range(1, order + 1):
            cross = Decimal(0)
            denominator = Decimal(0)
            for i in range(stage, len(values)):
                forward = sum(a[j] * values[i - j] for j in range(stage))
                backward = sum(a[j] * values[i - stage + j] for j in range(stage))
                cross += forward * backward
                denominator += forward * forward + backward * backward
            reflection = max(-bound, min(bound, -2 * cross / denominator))
            a = [Decimal(1)] + [a[j] + reflection * a[stage - j]
                                   for j in range(1, stage)] + [reflection]
            error *= 1 - reflection * reflection
        return a + [error]


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class BurgLpcContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temporary = tempfile.TemporaryDirectory(prefix='Burg LPC contracts ')
        cls.binaries = {}
        source = Path(__file__).parent / 'cpp/runtime_burg_lpc_test.cpp'
        for policy in ('off', 'fast'):
            binary = Path(cls.temporary.name) / ('burg-' + policy)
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

    def test_exact_direct_oracles_signals_scaling_bounds_transactions_and_no_allocation(self):
        for policy, binary in self.binaries.items():
            with self.subTest(contraction=policy):
                ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                self.assertIn('Burg LPC independent contracts passed', ran.stdout)

    def test_high_precision_original_sample_polynomial_oracle(self):
        fixtures = [
            ([1., 2., 3., 4.], 2),
            ([.25, -1., 2., .5, -.125, 3., 1.5, -.75, 2.25, .125, -2.], 5),
            ([((i * 17) % 31 - 15) / 16 for i in range(35)], 8),
        ]
        for policy, binary in self.binaries.items():
            for samples, order in fixtures:
                for limit in (.5, .999):
                    with self.subTest(contraction=policy, count=len(samples), order=order, limit=limit):
                        text = f'{len(samples)} {order} {limit}\n' + ' '.join(map(str, samples)) + '\n'
                        ran = subprocess.run([str(binary), '--fit'], input=text,
                                             capture_output=True, text=True, timeout=60)
                        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                        actual = [float(value) for value in ran.stdout.split()]
                        expected = decimal_polynomial_oracle(samples, order, limit)
                        self.assertEqual(len(actual), len(expected))
                        for value, target in zip(actual, expected):
                            self.assertAlmostEqual(value, float(target), delta=2e-11 * max(1., abs(float(target))))

    def test_documented_example(self):
        source = Path(__file__).resolve().parents[1] / 'examples/cpp_burg_lpc.cpp'
        binary = Path(self.temporary.name) / 'burg-example'
        built = subprocess.run([
            os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
            '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
            '-fno-fast-math', '-ffp-contract=off', *include_flags(), str(source), '-o', str(binary)
        ], capture_output=True, text=True, timeout=60)
        self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
        ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
        self.assertIn('Burg LPC order 8', ran.stdout)


if __name__ == '__main__':
    unittest.main()
