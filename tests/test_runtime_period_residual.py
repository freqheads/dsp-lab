"""Explicit-support, shared-denominator period residual contracts."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class PeriodResidualRuntime(unittest.TestCase):
    def test_analytic_failure_support_and_allocation_contracts(self):
        source = Path(__file__).parent / 'cpp/runtime_period_residual_test.cpp'
        for contraction in ('off', 'fast'):
            with self.subTest(contraction=contraction), tempfile.TemporaryDirectory(prefix='Period residual contracts ') as folder:
                binary = Path(folder) / 'residual'
                built = subprocess.run([
                    os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                    '-fno-fast-math', '-ffp-contract=' + contraction,
                    '-Wall', '-Wextra', '-Werror', '-pedantic',
                    *shlex.split(os.environ.get('CXXFLAGS', '')), *include_flags(),
                    str(source), '-o', str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
                self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                self.assertIn('Period residual contracts passed', ran.stdout)

    def test_callback_and_fast_math_compile_contracts(self):
        cases = (
            ('throwing', '[](double,double& x){x=1.;return true;}', [], 'reader must be noexcept'),
            ('nonbool', '[](double,double& x) noexcept {x=1.;return 1;}', [], 'reader must return bool'),
            ('fast_math', '[](double,double& x) noexcept {x=1.;return true;}', ['-ffast-math'],
             'period_residual_requires_no_fast_math_or_finite_only'),
            ('finite_only', '[](double,double& x) noexcept {x=1.;return true;}', ['-ffinite-math-only'],
             'period_residual_requires_no_fast_math_or_finite_only'),
        )
        for name, reader, flags, expected in cases:
            with self.subTest(name=name), tempfile.TemporaryDirectory(prefix='Period residual refusals ') as folder:
                source = Path(folder) / 'invalid.cpp'
                source.write_text('#include <dsp_lab/runtime_period_residual.hpp>\n'
                    'int main(){double a=0.;auto read=' + reader + ';'
                    'auto result=dsp_lab::runtime::experimental::comparePeriodResiduals<1>(read,&a,1,1.,2.,3.);'
                    'return result.usable()?0:1;}\n')
                built = subprocess.run([
                    os.environ.get('CXX', 'c++'), '-std=c++17', '-fno-fast-math',
                    *flags, *shlex.split(os.environ.get('CXXFLAGS', '')), *include_flags(),
                    '-fsyntax-only', str(source)], capture_output=True, text=True, timeout=60)
                self.assertNotEqual(built.returncode, 0)
                self.assertIn(expected, built.stderr)


if __name__ == '__main__':
    unittest.main()
