"""Optional synthetic pure-ALU differential using caller-provided DSP56300."""
import json
import os
from pathlib import Path
import subprocess
import sys
import unittest

from dsp_lab.workspace import audio_workspace

ROOT = Path(__file__).resolve().parents[1]
SOURCE = os.environ.get('DSP_LAB_DSP56300_SOURCE')
BUILD = os.environ.get('DSP_LAB_DSP56300_BUILD')


@unittest.skipUnless(SOURCE and BUILD, 'external DSP56300 source/build not configured')
class ExternalAccumulatorLogic(unittest.TestCase):
    def check_original(self, sanitized):
        with audio_workspace() as folder:
            receipt = folder / 'report.json'
            command = [sys.executable,
                       str(ROOT / 'tools/check_dsp56300_accumulator_logic.py'),
                       '--source', str(Path(SOURCE) / 'source/cpu/dsp56300/source'),
                       '--build', str(Path(BUILD) / 'dsp'), '--output', str(receipt)]
            if sanitized:
                command.append('--ubsan')
            result = subprocess.run(command, capture_output=True, text=True, timeout=600)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertEqual(result.stderr, '')
            self.assertIn('PASS synthetic_accumulator_logic ', result.stdout)
            report = json.loads(receipt.read_text())
            for field in ('source_stable', 'original_source_stable',
                          'libraries_stable', 'scratch_removed'):
                self.assertTrue(report[field])
            self.assertEqual(report['validated_output_counts']['total_cases'], '2359536')
            self.assertFalse(Path(report['owned_workspace']).exists())

    def test_original_optimized(self):
        self.check_original(False)

    def test_original_sanitized(self):
        self.check_original(True)
