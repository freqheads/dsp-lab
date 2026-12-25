"""Checked finite FFT source preservation and strict numerical contracts.

Child stdout retains exact-case counts and the first changed sample bit patterns
on failure. A failing bit comparison is not replaced by the DFT error screen.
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


class FiniteFFTSourcePreservation(unittest.TestCase):
    def test_original_prepared_body_and_default_paired_projection_are_literal(self):
        header = get_include() / 'dsp_lab/runtime_prepared_fft.hpp'
        text = header.read_text()
        start = text.index('    bool runPrefix(Complex*')
        opening = text.index('{', start)
        depth = 0
        body = None
        for position in range(opening, len(text)):
            if text[position] == '{':
                depth += 1
            elif text[position] == '}':
                depth -= 1
                if depth == 0:
                    body = text[opening:position + 1]
                    break
        self.assertIsNotNone(body)
        self.assertEqual(hashlib.sha256(body.encode()).hexdigest(),
                         '442fff96a8b684d7b387202f7578512191fae5dd970591e2d2e20b4f703289e7')
        paired = (get_include() / 'dsp_lab/runtime_paired_real_fft.hpp').read_text()
        declaration = ('template<std::size_t Capacity, class T=double,\n'
                       '         class PlanType=PreparedRadix2FFT<Capacity,T>> struct PairedRealFFT {')
        self.assertEqual(paired.count(declaration), 1)
        self.assertEqual(paired.count('    using Plan=PlanType;'), 1)
        original = paired.replace(declaration,
            'template<std::size_t Capacity, class T=double> struct PairedRealFFT {').replace(
            '    using Plan=PlanType;', '    using Plan=PreparedRadix2FFT<Capacity,T>;')
        self.assertEqual(hashlib.sha256(original.encode()).hexdigest(),
                         '13a117e5b7719828f826c1f6b54cf68e6c727c2f78c2e83ba04160009f5f78f0')


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class FiniteFFTContracts(unittest.TestCase):
    def test_strict_sample_bits_guards_fallback_FZ_and_allocation(self):
        source = Path(__file__).parent / 'cpp/runtime_finite_prepared_fft_test.cpp'
        for policy in ('default', 'off'):
            with self.subTest(contraction=policy), tempfile.TemporaryDirectory() as directory:
                binary = Path(directory) / 'finite-fft'
                flags = ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                         *shlex.split(os.environ.get('CXXFLAGS', '')), '-fno-fast-math']
                if policy == 'off':
                    flags.append('-ffp-contract=off')
                built = subprocess.run([os.environ.get('CXX', 'c++'), *flags,
                    *include_flags(), str(source), '-o', str(binary)],
                    capture_output=True, text=True, timeout=90)
                self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=90)
                # Keep the complete returned case/difference stream in a failure.
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
                self.assertIn('finite_fft checks=', result.stdout)
                self.assertIn('different_components=0', result.stdout)
                self.assertIn('processing_allocations=0 processing_frees=0', result.stdout)

    def test_explicit_wrapper_rejects_unsafe_math_build(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / 'unsafe.cpp'
            source.write_text('#include <dsp_lab/runtime_finite_prepared_fft.hpp>\nint main() {}\n')
            result = subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17',
                *shlex.split(os.environ.get('CXXFLAGS', '')), '-ffast-math',
                *include_flags(), '-fsyntax-only', str(source)],
                capture_output=True, text=True, timeout=60)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('Checked finite FFT requires ordinary', result.stderr)

    def test_complete_example(self):
        source = Path(__file__).parents[1] / 'examples/cpp_finite_prepared_fft.cpp'
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / 'example'
            built = subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
                *shlex.split(os.environ.get('CXXFLAGS', '')), '-fno-fast-math',
                *include_flags(), str(source), '-o', str(binary)],
                capture_output=True, text=True, timeout=90)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertIn('finite_runs=2 fallback_runs=0 rejected_calls=0', ran.stdout)


if __name__ == '__main__':
    unittest.main()
