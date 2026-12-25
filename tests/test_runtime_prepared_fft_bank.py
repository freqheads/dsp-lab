"""Actual per-size table/output bits and geometric bank contracts.

No table or output difference is excused by a fitted numerical tolerance.
Compiler stdout retains the first changed table/sample bits on failure.
"""
import hashlib
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import get_include, include_flags


class PreparedFFTBankSource(unittest.TestCase):
    def test_prepared_change_is_only_two_diagnostic_getters(self):
        text = (get_include() / 'dsp_lab/runtime_prepared_fft.hpp').read_text()
        start = text.index('    // Setup/diagnostic reads only;')
        end = text.index('    // Natural-order input/output,', start)
        original = text[:start] + text[end:]
        self.assertEqual(hashlib.sha256(original.encode()).hexdigest(),
                         'fb82e23b2ba7894baf65fca7e36b2e45952b39d55acc368c50361f4e17de6a68')


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class PreparedFFTBankContracts(unittest.TestCase):
    def test_actual_tables_full_outputs_guards_and_counters(self):
        source = Path(__file__).parent / 'cpp/runtime_prepared_fft_bank_test.cpp'
        for policy in ('default', 'off'):
            with self.subTest(contraction=policy), tempfile.TemporaryDirectory() as directory:
                binary = Path(directory) / 'bank-fft'
                flags = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                         *shlex.split(os.environ.get('CXXFLAGS', '')), '-fno-fast-math']
                if policy == 'off':
                    flags.append('-ffp-contract=off')
                built = subprocess.run([os.environ.get('CXX', 'c++'), *flags,
                    *include_flags(), str(source), '-o', str(binary)],
                    capture_output=True, text=True, timeout=120)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn('bank_fft checks=', result.stdout)
                self.assertIn('table_differences=0 output_differences=0', result.stdout)
                self.assertIn('processing_allocations=0 processing_frees=0', result.stdout)

    def test_invalid_compile_time_bounds(self):
        for arguments in ('0,8192,double', '96,8192,double', '2,3,double',
                          '128,64,double', '64,~std::size_t(0),double', '64,8192,int'):
            with self.subTest(arguments=arguments), tempfile.TemporaryDirectory() as directory:
                source = Path(directory) / 'invalid.cpp'
                source.write_text('#include <dsp_lab/runtime_prepared_fft_bank.hpp>\n'
                    'dsp_lab::runtime::PreparedRadix2FFTBank<' + arguments + '> bank;\nint main() {}\n')
                result = subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17',
                    *shlex.split(os.environ.get('CXXFLAGS', '')), *include_flags(),
                    '-fsyntax-only', str(source)], capture_output=True, text=True, timeout=60)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn('FFT bank', result.stderr)

    def test_complete_installed_header_example(self):
        source = Path(__file__).parents[1] / 'examples/cpp_prepared_fft_bank.cpp'
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / 'example'
            built = subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                *shlex.split(os.environ.get('CXXFLAGS', '')), '-fno-fast-math',
                *include_flags(), str(source), '-o', str(binary)],
                capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertIn('prepared_plans=8 runs_N1024=2 rejected_calls=0', ran.stdout)


if __name__ == '__main__':
    unittest.main()
