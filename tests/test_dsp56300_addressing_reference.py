"""Optional differential check against a caller-provided DSP56300 emulator."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = os.environ.get('DSP_LAB_DSP56300_SOURCE')
BUILD = os.environ.get('DSP_LAB_DSP56300_BUILD')


@unittest.skipUnless(SOURCE and BUILD, 'external DSP56300 source/build not configured')
class ExternalAddressing(unittest.TestCase):
    def check_original(self, sanitized):
        source, build = Path(SOURCE), Path(BUILD)
        cpu = source / 'source/cpu/dsp56300/source'
        libraries = [build / 'dsp' / x for x in ('dsp56kEmu/libdsp56kEmu.a',
                     'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
        with tempfile.TemporaryDirectory(prefix='dsp56300 address registers ') as folder:
            binary = Path(folder) / 'reference'
            command = [os.environ.get('CXX', 'c++'), '-std=c++17', '-Wall', '-Wextra',
                       '-Werror', '-pedantic', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                       *shlex.split(os.environ.get('CXXFLAGS', '')),
                       '-I' + str(ROOT / 'src/dsp_lab/include'), '-isystem', str(cpu),
                       '-isystem', str(cpu / 'asmjit/src')]
            oracle = Path(folder) / 'external-oracle.o'
            compiled = subprocess.run(command + ['-O2', '-c',
                str(ROOT / 'tests/cpp/dsp56300_addressing_oracle.cpp'), '-o', str(oracle)],
                capture_output=True, text=True, timeout=120)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            command += ['-O1' , '-fsanitize=undefined', '-fno-sanitize-recover=all'] if sanitized else ['-O2']
            command += [str(ROOT / 'tests/cpp/dsp56300_addressing_reference.cpp'), str(oracle),
                        *map(str, libraries), '-lpthread', '-o', str(binary)]
            compiled = subprocess.run(command, capture_output=True, text=True, timeout=120)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
            result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stderr, '')
            self.assertEqual(result.stdout.count('MMU based DSP memory setup successful'), 1, result.stdout)
            self.assertNotIn('fallback', result.stdout.lower())
            self.assertIn('PASS DSP56300 full modifier addressing', result.stdout)
            print(result.stdout, end='')

    def test_original_optimized(self):
        self.check_original(False)

    def test_original_sanitized(self):
        self.check_original(True)
