"""Experimental blocked YIN contracts with explicit summation and FP traits."""
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


ROOT = Path(__file__).resolve().parents[1]
CXX = os.environ.get('CXX', 'c++')


@unittest.skipUnless(shutil.which(CXX), 'C++17 compiler unavailable')
class BlockedYinContracts(unittest.TestCase):
    def flags(self):
        return [CXX, '-std=c++17', '-O2', '-fno-fast-math', '-Wall', '-Wextra',
                '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                *include_flags()]

    def test_blocked_window_phase_lifecycle_and_fp_scopes(self):
        arm = platform.machine().lower() in ('arm64', 'aarch64')
        with tempfile.TemporaryDirectory(prefix='experimental blocked yin ') as directory:
            for contraction in ('compiler-default', 'off'):
                with self.subTest(contraction=contraction):
                    binary = Path(directory) / contraction
                    flags = self.flags() + (['-ffp-contract=off'] if contraction == 'off' else [])
                    built = subprocess.run(
                        [*flags, str(ROOT / 'tests/cpp/runtime_blocked_yin_test.cpp'),
                         '-o', str(binary)], capture_output=True, text=True, timeout=120)
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                    ran = subprocess.run([str(binary)], capture_output=True,
                                         text=True, timeout=120)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    rows = [json.loads(line) for line in ran.stdout.splitlines()
                            if line.startswith('{')]
                    self.assertTrue(rows, ran.stdout)
                    report = rows[-1]
                    self.assertEqual(report['schema'], 'dsp-lab-blocked-yin-contracts-v1')
                    self.assertEqual(report['failures'], 0, report)
                    self.assertGreater(report['checks'], 1000)
                    self.assertEqual(report['fp_scopes'], 2 if arm else 1)
                    self.assertEqual(report['block_size'], 8)
                    self.assertIs(report['preserves_accumulator_sequence'], False)
                    self.assertEqual(report['compiled_lanes'], 4 if arm else 1)

    def test_complete_example(self):
        arm = platform.machine().lower() in ('arm64', 'aarch64')
        with tempfile.TemporaryDirectory(prefix='experimental blocked yin example ') as directory:
            binary = Path(directory) / 'example'
            built = subprocess.run(
                [*self.flags(), str(ROOT / 'examples/cpp_blocked_yin.cpp'),
                 '-o', str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            report = json.loads(ran.stdout)
            self.assertEqual(report['schema'], 'dsp-lab-blocked-yin-example-v1')
            self.assertTrue(report['passed'])
            self.assertEqual(report['sample_rate'], 256)
            self.assertEqual(report['pushes'], 1024)
            self.assertEqual(report['required_history'], 321)
            self.assertEqual(report['first_ready'], 321)
            self.assertEqual(report['estimates'], 101)
            self.assertTrue(report['ready'])
            self.assertTrue(report['voiced'])
            self.assertEqual(report['rounded_period'], 16)
            self.assertEqual(report['block_size'], 8)
            self.assertIs(report['preserves_accumulator_sequence'], False)
            self.assertEqual(report['compiled_lanes'], 4 if arm else 1)
            self.assertTrue(report['caller_environment_restored'])


if __name__ == '__main__':
    unittest.main()
