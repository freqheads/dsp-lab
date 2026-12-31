"""Optional full-slot stack differential against caller-provided DSP56300."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = os.environ.get('DSP_LAB_DSP56300_SOURCE')
BUILD = os.environ.get('DSP_LAB_DSP56300_BUILD')


@unittest.skipUnless(SOURCE and BUILD, 'external DSP56300 source/build not configured')
class ExternalStack(unittest.TestCase):
    def check_original(self, sanitized):
        with tempfile.TemporaryDirectory(prefix='dsp56300 full stack ') as folder:
            command = [sys.executable, str(ROOT / 'tools/check_dsp56300_stack.py'),
                       '--source', str(Path(SOURCE) / 'source/cpu/dsp56300/source'),
                       '--build', str(Path(BUILD) / 'dsp'),
                       '--output', str(Path(folder) / 'report.json')]
            if sanitized:
                command.append('--ubsan')
            result = subprocess.run(command, capture_output=True, text=True, timeout=180)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stderr, '')
            self.assertIn('PASS architecture-only stack runtime admitted=53584', result.stdout)

    def test_original_optimized(self):
        self.check_original(False)

    def test_original_sanitized(self):
        self.check_original(True)
