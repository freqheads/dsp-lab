"""Exercise temporary test audio on success, failure, and consecutive cases."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import unittest

from dsp_lab.workspace import run_case
from dsp_lab.hygiene import violations
import dsp_lab.workspace
WORKSPACE_SCRIPT = Path(dsp_lab.workspace.__file__)



class TemporaryAudioTests(unittest.TestCase):
    def test_each_case_is_removed_before_the_next_and_reports_survive(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            prior = None
            for index in range(3):
                report = root / f'case{index}.json'
                code = ("import json,os,wave;from pathlib import Path;"
                        "p=Path('probe.wav');w=wave.open(str(p),'wb');"
                        "w.setparams((2,2,48000,0,'NONE','not compressed'));"
                        "w.writeframes(bytes(192));w.close();"
                        "Path(os.environ['TMPDIR'],'output.npy').write_bytes(b'generated');"
                        f"Path({str(report)!r}).write_text(json.dumps({{'cwd':str(Path.cwd())}}))")
                run_case([sys.executable, '-c', code], check=True)
                current = Path(json.loads(report.read_text())['cwd'])
                self.assertFalse(current.exists())
                self.assertNotEqual(current, prior)
                if prior:
                    self.assertFalse(prior.exists())
                prior = current
            self.assertEqual(len(list(root.glob('*.json'))), 3)

    def test_failed_case_cleans_partial_audio_and_keeps_unowned_files(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            original = root / 'existing.wav'
            original.write_bytes(b'preexisting input')
            marker = root / 'scratch.txt'
            code = ("import sys;from pathlib import Path;"
                    "Path('partial.wav').write_bytes(b'partial');"
                    f"Path({str(marker)!r}).write_text(str(Path.cwd()));sys.exit(7)")
            with self.assertRaises(subprocess.CalledProcessError) as failure:
                run_case([sys.executable, '-c', code], check=True)
            self.assertEqual(failure.exception.returncode, 7)
            self.assertFalse(Path(marker.read_text()).exists())
            self.assertEqual(original.read_bytes(), b'preexisting input')

    def test_command_placeholder_points_to_owned_workspace(self):
        result = run_case([sys.executable, '-c',
                           "import sys;from pathlib import Path;print(Path(sys.argv[1]).parent==Path.cwd())",
                           '{audio_dir}/generated.wav'], check=True, text=True, capture_output=True)
        self.assertEqual(result.stdout.strip(), 'True')

    @unittest.skipIf(os.name == 'nt', 'POSIX graceful-termination contract')
    def test_terminated_suite_cleans_audio_from_interrupted_case(self):
        with tempfile.TemporaryDirectory() as folder:
            marker = Path(folder) / 'started.txt'
            code = ("import time;from pathlib import Path;"
                    "Path('partial.wav').write_bytes(b'partial');"
                    f"Path({str(marker)!r}).write_text(str(Path.cwd()));time.sleep(30)")
            with subprocess.Popen([sys.executable, str(WORKSPACE_SCRIPT), '--',
                                   sys.executable, '-c', code],
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE) as process:
                deadline = time.monotonic() + 5
                while not marker.exists() and time.monotonic() < deadline and process.poll() is None:
                    time.sleep(.02)
                self.assertTrue(marker.exists(), 'Child did not start')
                process.terminate()
                process.communicate(timeout=5)
                self.assertEqual(process.returncode, 143)
                self.assertFalse(Path(marker.read_text()).exists())

    def test_git_guard_detects_extension_and_renamed_waveform(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            subprocess.run(['git', 'init', '-q', str(root)], check=True)
            (root / 'render.WAV').write_bytes(b'audio')
            (root / 'renamed.dat').write_bytes(b'RIFF\x00\x00\x00\x00WAVE')
            (root / 'report.json').write_text('{"peak": 0.5}')
            subprocess.run(['git', '-C', str(root), 'add', '.'], check=True)
            # The guard must check what would be committed, not later edits.
            (root / 'renamed.dat').write_text('working copy was changed after staging')
            self.assertEqual(violations(root), ['renamed.dat', 'render.WAV'])
            subprocess.run(['git', '-C', str(root), 'rm', '-q', '-f', 'render.WAV', 'renamed.dat'], check=True)
            self.assertEqual(violations(root), [])


if __name__ == '__main__':
    unittest.main()
