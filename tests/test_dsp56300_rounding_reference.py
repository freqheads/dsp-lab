"""Optional actual-SR rounding differential against caller-provided DSP56300."""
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
class ExternalRounding(unittest.TestCase):
    def check_original(self, sanitized, semantics=False):
        with tempfile.TemporaryDirectory(prefix='dsp56300 rounding ') as folder:
            command = [sys.executable, str(ROOT / ('tools/capture_dsp56300_rounding_semantics.py' if semantics else 'tools/check_dsp56300_rounding.py')),
                       '--source', str(Path(SOURCE) / 'source/cpu/dsp56300/source'),
                       '--build', str(Path(BUILD) / 'dsp'),
                       '--output', str(Path(folder) / 'report.json')]
            if sanitized:
                command.append('--ubsan')
            result = subprocess.run(command, capture_output=True, text=True, timeout=180)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stderr, '')
            self.assertIn('cases=786432 ', result.stdout)

    def test_original_optimized(self):
        self.check_original(False)

    def test_original_sanitized(self):
        self.check_original(True)

    def test_independent_semantics_optimized(self):
        self.check_original(False, True)

    def test_independent_semantics_sanitized(self):
        self.check_original(True, True)
