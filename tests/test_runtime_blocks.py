"""Portable block contracts require no CMSIS download or compiled backend."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import unittest

from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++ compiler unavailable')
class RuntimeBlocks(unittest.TestCase):
    def compile(self, source, output):
        return subprocess.run([os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-g', '-ffp-contract=off', '-fstack-usage',
            '-Wall', '-Wextra', '-Werror', '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
            *include_flags(), str(source), '-o', str(output)], capture_output=True, text=True)

    def test_portable_contracts_without_cmsis(self):
        with tempfile.TemporaryDirectory(prefix='block contracts ') as folder:
            binary = Path(folder) / 'contracts'
            built = self.compile(ROOT/'tests/cpp/runtime_blocks_test.cpp', binary)
            self.assertEqual(built.returncode, 0, built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            stack = '\n'.join(p.read_text() for p in Path(folder).glob('*.su')) if run.returncode else ''
            trace = ''
            if run.returncode < 0 and sys.platform.startswith('linux') and shutil.which('gdb'):
                debug = subprocess.run(['gdb', '--batch', '-nx', '-ex', 'run', '-ex', 'bt',
                    '-ex', 'x/4i $pc', '--args', str(binary)], capture_output=True, text=True, timeout=30)
                trace = debug.stdout + debug.stderr
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr + stack + trace)
            self.assertIn('allocation contracts pass', run.stdout)

    def test_cmsis_requires_explicit_backend_linkage(self):
        with tempfile.TemporaryDirectory(prefix='block rejection ') as folder:
            source = Path(folder)/'bad.cpp'
            source.write_text('#include <dsp_lab/runtime_blocks.hpp>\n'
                'int main(){dsp_lab::runtime::BiquadCascadeF64<1, '
                'dsp_lab::runtime::BlockBackend::cmsisNeon, '
                'dsp_lab::runtime::TransposedArithmetic::fused> filter;}\n')
            built = self.compile(source, Path(folder)/'bad')
            self.assertNotEqual(built.returncode, 0)
            self.assertIn('link DSPLab::cmsis_runtime', built.stderr)

    def test_cmsis_cannot_silently_change_separate_arithmetic(self):
        with tempfile.TemporaryDirectory(prefix='arithmetic rejection ') as folder:
            source = Path(folder)/'bad.cpp'
            source.write_text('#define DSP_LAB_HAS_CMSIS_NEON 1\n'
                '#include <dsp_lab/runtime_blocks.hpp>\n'
                'int main(){dsp_lab::runtime::BiquadCascadeF64<1, '
                'dsp_lab::runtime::BlockBackend::cmsisNeon> filter;}\n')
            built = self.compile(source, Path(folder)/'bad')
            self.assertNotEqual(built.returncode, 0)
            self.assertIn('requires explicit fused arithmetic', built.stderr)
