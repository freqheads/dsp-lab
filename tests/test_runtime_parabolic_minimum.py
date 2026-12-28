"""Three-point nonnegative score refinement, explicit refusals and model limits."""
import json
import os
import platform
from pathlib import Path
import shlex
import shutil
import unittest

from dsp_lab.cpp import include_flags
from dsp_lab.workspace import audio_workspace, run_case

ROOT = Path(__file__).resolve().parents[1]
CXX = os.environ.get('CXX', 'c++')


@unittest.skipUnless(shutil.which(CXX), 'C++17 compiler unavailable')
class ParabolicMinimumContracts(unittest.TestCase):
    def flags(self):
        return [CXX, '-std=c++17', '-O2', '-fno-fast-math', '-Wall', '-Wextra',
                '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                *include_flags()]

    def test_independent_quadratics_domain_fp_allocation_and_harmonic_models(self):
        with audio_workspace() as work:
            for mode, extra in [('compiler-default', []), ('off', ['-ffp-contract=off'])]:
                with self.subTest(contraction=mode):
                    binary = work / ('contracts-' + mode)
                    built = run_case([*self.flags(), *extra,
                        str(ROOT / 'tests/cpp/runtime_parabolic_minimum_test.cpp'), '-o', str(binary)],
                        capture_output=True, text=True, timeout=30)
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                    ran = run_case([str(binary)], capture_output=True, text=True, timeout=30)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    result = json.loads(ran.stdout)
                    self.assertTrue(result['passed'])
                    self.assertGreater(result['checks'], 1000)
                    self.assertEqual(result['failures'], 0)
                    self.assertEqual(result['helper_allocations'], 0)
                    self.assertEqual(result['helper_frees'], 0)
                    self.assertTrue(result['stationary_models_are_not_audio_or_tracker_runs'])

    def test_unsafe_compilation_rejected(self):
        code = '#include <dsp_lab/runtime_parabolic_minimum.hpp>\n'
        for flag in ('-ffast-math', '-ffinite-math-only'):
            with self.subTest(flag=flag):
                result = run_case([*self.flags(), flag, '-fsyntax-only', '-x', 'c++', '-'],
                    input=code, capture_output=True, text=True, timeout=30)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('parabolic_minimum_requires_no_fast_math_or_finite_only', result.stderr)

    def test_available_denormal_modes_and_normal_negative_fit_underflow(self):
        machine = platform.machine().lower()
        if machine not in ('arm64', 'aarch64', 'x86_64', 'amd64', 'i386', 'i686'):
            self.skipTest('No native denormal-control adapter for this architecture')
        with audio_workspace() as work:
            for mode, extra in [('compiler-default', []), ('off', ['-ffp-contract=off'])]:
                with self.subTest(contraction=mode):
                    binary = work / ('denormals-' + mode)
                    built = run_case([*self.flags(), *extra,
                        str(ROOT / 'tests/cpp/runtime_parabolic_minimum_denormal_test.cpp'), '-o', str(binary)],
                        capture_output=True, text=True, timeout=30)
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                    ran = run_case([str(binary)], capture_output=True, text=True, timeout=30)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    result = json.loads(ran.stdout)
                    self.assertTrue(result['passed'])
                    self.assertEqual(result['failures'], 0)
                    self.assertTrue(result['controls_restored'])
                    self.assertEqual(result['scopes'], 8 if machine in ('arm64', 'aarch64') else 16)
                    self.assertTrue(all(row['positive_control_matches'] for row in result['modes']))
                    for row in result['modes']:
                        witness = row['cases'][-1]
                        self.assertEqual(witness['case'], 'all_normal_negative_subnormal_fit')
                        self.assertFalse(witness['refined'])
                        self.assertEqual(witness['value_bits_hex'], '0010000000000000')

    def test_example(self):
        with audio_workspace() as work:
            binary = work / 'example'
            built = run_case([*self.flags(), str(ROOT / 'examples/cpp_parabolic_minimum.cpp'), '-o', str(binary)],
                capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = run_case([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertEqual(json.loads(ran.stdout), {'refined': True, 'offset': .25, 'value': .015625})


if __name__ == '__main__':
    unittest.main()
