"""Explicit acquisition batching: exact public state, lifecycle and FP scopes."""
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


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class NeumaierStartupContracts(unittest.TestCase):
    def flags(self):
        flags = [os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-fno-fast-math',
                 '-Wall', '-Wextra', '-Werror', '-pedantic',
                 *shlex.split(os.environ.get('CXXFLAGS', '')),
                 '-I' + str(ROOT / 'src/dsp_lab/include'), *include_flags()]
        if platform.system() == 'Darwin':
            sdk = Path(subprocess.check_output(['xcrun', '--show-sdk-path'], text=True).strip())
            flags += ['-isystem', str(sdk / 'usr/include/c++/v1')]
        return flags

    def test_current_header_default_explicit_eager_and_deferred_startup(self):
        with tempfile.TemporaryDirectory(prefix='neumaier startup contracts ') as directory:
            for contraction in ('compiler-default', 'off'):
                with self.subTest(contraction=contraction):
                    binary = Path(directory) / contraction
                    command = self.flags()
                    if contraction == 'off':
                        command += ['-ffp-contract=off']
                    built = subprocess.run(
                        [*command, str(ROOT / 'tests/cpp/runtime_neumaier_startup_test.cpp'),
                         '-o', str(binary)], capture_output=True, text=True, timeout=90)
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                    ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    result = json.loads(ran.stdout)
                    self.assertTrue(result['passed'], result)
                    self.assertEqual(result['failures'], 0)
                    self.assertGreater(result['checks'], 100000)
                    self.assertEqual((result['cells'], result['scenarios'], result['backends']), (8, 5, 3))
                    self.assertEqual(result['processing_allocations'], 0)
                    self.assertEqual(result['processing_frees'], 0)
                    if platform.machine().lower() in ('aarch64', 'arm64'):
                        self.assertEqual(result['native_arm64_fz_scopes'], 2)
                        self.assertEqual(result['environment_scopes'], 2)
                    else:
                        self.assertEqual(result['native_arm64_fz_scopes'], 0)
                        self.assertEqual(result['environment_scopes'], 1)

    def test_invalid_startup_policies_are_compile_errors(self):
        common = '#include <dsp_lab/runtime_pitch_neumaier.hpp>\nnamespace rt=dsp_lab::runtime;\n'
        cases = (
            ('rt::RollingYinBackend::scalar,rt::RollingYinLagUpdate::deferred8,'
             'static_cast<rt::RollingYinStartupLagUpdate>(2)',
             'Unsupported startup lag-update policy'),
            ('rt::RollingYinBackend::scalar,rt::RollingYinLagUpdate::eager,'
             'rt::RollingYinStartupLagUpdate::deferred8',
             'Deferred startup requires the deferred8 lag-update policy'),
            ('rt::RollingYinBackend::neon4TwoSum,rt::RollingYinLagUpdate::deferred8,'
             'rt::RollingYinStartupLagUpdate::deferred8',
             'neon4TwoSum requires the eager lag update policy'),
        )
        for parameters, expected in cases:
            with self.subTest(parameters=parameters):
                source = common + 'static_assert(sizeof(rt::NeumaierRollingYin<' + parameters + '>)>0);\n'
                built = subprocess.run([*self.flags(), '-fsyntax-only', '-x', 'c++', '-'],
                                       input=source, capture_output=True, text=True, timeout=60)
                self.assertNotEqual(built.returncode, 0)
                self.assertIn(expected, built.stderr)

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix='neumaier startup example ') as directory:
            binary = Path(directory) / 'example'
            built = subprocess.run([*self.flags(), str(ROOT / 'examples/cpp_neumaier_startup.cpp'),
                                    '-o', str(binary)], capture_output=True, text=True, timeout=90)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            result = json.loads(ran.stdout)
            self.assertEqual(result['first_ready_sample'], result['required_history_samples'])
            self.assertEqual(result['samples_seen'], 4096)
            self.assertTrue(result['voiced'])
            self.assertLess(abs(result['frequency_hz'] - 220.), 1.)


if __name__ == '__main__':
    unittest.main()
