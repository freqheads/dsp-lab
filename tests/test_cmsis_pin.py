"""Dependency pin failures are checked offline without a CMSIS checkout."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which('cmake'), 'CMake unavailable')
class CmsisPin(unittest.TestCase):
    def run_check(self, folder):
        return subprocess.run(['cmake', '-DDSP_LAB_CMSIS_DSP_DIR='+str(folder),
            '-P', str(ROOT/'cmake/CMSISDSPPin.cmake')], capture_output=True, text=True, timeout=30)

    def test_missing_pin_is_a_clear_error(self):
        with tempfile.TemporaryDirectory(prefix='missing cmsis ') as folder:
            result = self.run_check(folder)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('Missing pinned CMSIS-DSP file: LICENSE', result.stderr)

    def test_different_source_is_not_silently_accepted(self):
        with tempfile.TemporaryDirectory(prefix='different cmsis ') as folder:
            (Path(folder)/'LICENSE').write_text('unreviewed dependency\n')
            result = self.run_check(folder)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('CMSIS-DSP source pin mismatch: LICENSE', result.stderr)
