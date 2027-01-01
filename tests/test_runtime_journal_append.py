"""Complete staged histories survive capacity changes and atomic rejection."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CXX = os.environ.get('CXX', 'c++')


@unittest.skipUnless(shutil.which(CXX), 'C++17 compiler unavailable')
class RuntimeJournalAppend(unittest.TestCase):
    def contracts(self, flags):
        with tempfile.TemporaryDirectory(prefix='runtime journal append ') as folder:
            binary = Path(folder) / 'contracts'
            command = [CXX, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-pedantic', *shlex.split(os.environ.get('CXXFLAGS', '')),
                       *flags, '-I' + str(ROOT / 'src/dsp_lab/include'),
                       str(ROOT / 'tests/cpp/runtime_journal_append_test.cpp'), '-o', str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn('PASS atomic cross-capacity journal append histories=', run.stdout)
            self.assertIn('allocations=0\n', run.stdout)

    def test_contracts(self):
        self.contracts(())

    def test_address_and_undefined_behavior_sanitizers(self):
        self.contracts(('-fsanitize=address,undefined', '-fno-sanitize-recover=all'))
