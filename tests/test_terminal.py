"""Run real fork/PTY contracts in a fresh dedicated interpreter worker."""
import os
from pathlib import Path
import subprocess
import sys
import unittest


@unittest.skipUnless(os.name == 'posix', 'POSIX PTY required')
class TerminalWorkerTests(unittest.TestCase):
    def test_fresh_worker_contracts(self):
        # Do not fork a PTY from the broad suite after NumPy, BLAS, browser or
        # framework imports. Python thread counts cannot prove native safety.
        environment = {key:os.environ[key] for key in
                       ('PATH','HOME','TMPDIR','TEMP','TMP','PYTHONPATH','LANG','LC_ALL')
                       if key in os.environ}
        environment['PYTHONDONTWRITEBYTECODE'] = '1'
        result = subprocess.run([sys.executable, str(Path(__file__).parent/'fixtures/terminal_contracts.py'), '-v'],
                                env=environment, capture_output=True, text=True, timeout=45)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('Ran 8 tests', result.stderr)


if __name__ == '__main__': unittest.main()
