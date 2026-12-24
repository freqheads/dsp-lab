"""Opt-in compensated tracker, float storage and certified-history contracts."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class OptionalPrecisionRuntime(unittest.TestCase):
    def compile_run(self, source, contraction='off', definitions=(), arguments=()):
        with tempfile.TemporaryDirectory(prefix='optional runtime contracts ') as folder:
            binary = Path(folder) / 'contracts'
            built = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                '-fno-fast-math', '-ffp-contract=' + contraction,
                '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')),
                *definitions, *include_flags(), str(source), '-o', str(binary)
            ], capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            for argument in arguments or (None,):
                result = subprocess.run([str(binary), *([argument] if argument else [])],
                                        capture_output=True, text=True, timeout=120)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_tracker_independent_oracle_lifecycle_and_allocation(self):
        source = Path(__file__).parent / 'cpp/runtime_neumaier_contracts.cpp'
        for deferred in (0, 1):
            for contraction in ('off', 'fast'):
                with self.subTest(deferred=deferred, contraction=contraction):
                    self.compile_run(source, contraction, ('-DTEST_DEFERRED=' + str(deferred),),
                        ('configuration', 'oracle', 'reset', 'cadence', 'moves',
                         'signals', 'drift', 'allocation'))

    def test_preparation_failure_and_pending_state_moves(self):
        self.compile_run(Path(__file__).parent / 'cpp/runtime_neumaier_transaction_test.cpp')

    def test_explicit_negative_difference_repair_contracts(self):
        for contraction in ('off', 'fast'):
            with self.subTest(contraction=contraction):
                self.compile_run(Path(__file__).parent /
                    'cpp/runtime_neumaier_negative_repair_test.cpp', contraction)

    def test_explicit_negative_difference_repair_example(self):
        self.compile_run(Path(__file__).resolve().parents[1] /
                         'examples/cpp_negative_difference_repair.cpp')

    def test_prepared_float_coefficients_and_storage(self):
        for name in ('runtime_float_phase_test', 'runtime_float_storage_test',
                     'runtime_certified_float_test', 'runtime_certified_history_test',
                     'runtime_float_lifetime_test'):
            for contraction in ('off', 'fast'):
                with self.subTest(test=name, contraction=contraction):
                    self.compile_run(Path(__file__).parent / ('cpp/' + name + '.cpp'),
                                     contraction, ('-DTEST_PREPARED_PHASES=256',))

    def test_prepared_float_differences(self):
        source = Path(__file__).parent / 'cpp/runtime_prepared_float_delta_test.cpp'
        for phases in (256, 1024):
            for contraction in ('off', 'fast'):
                with self.subTest(phases=phases, contraction=contraction):
                    self.compile_run(source, contraction,
                                     ('-DTEST_PREPARED_PHASES=' + str(phases),))

    def test_prepared_float_difference_example(self):
        self.compile_run(Path(__file__).resolve().parents[1] /
                         'examples/cpp_prepared_float_deltas.cpp')

    def test_documented_example(self):
        self.compile_run(Path(__file__).resolve().parents[1] /
                         'examples/cpp_compensated_float_runtime.cpp')


if __name__ == '__main__':
    unittest.main()
