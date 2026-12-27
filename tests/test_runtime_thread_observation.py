"""Actual native identity and injected read-only scheduling diagnostic contracts."""
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import tempfile
import unittest
import zipfile

from dsp_lab.cpp import include_flags
from dsp_lab.profiling import read_profile_zip


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class ThreadObservationContracts(unittest.TestCase):
    def flags(self):
        return [os.environ.get('CXX', 'c++'), '-std=c++17', '-O2', '-Wall', '-Wextra',
                '-Werror', '-pedantic', '-pthread', *shlex.split(os.environ.get('CXXFLAGS', '')),
                *include_flags()]

    def test_actual_and_injected_observations(self):
        with tempfile.TemporaryDirectory(prefix='thread observation contracts ') as directory:
            binary = Path(directory) / 'contracts'
            built = subprocess.run([*self.flags(), str(ROOT / 'tests/cpp/runtime_thread_observation_test.cpp'),
                                    '-o', str(binary)], capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            reports = Path(directory) / 'reports'
            ran = subprocess.run([str(binary), str(reports)], capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            row = json.loads(ran.stdout)
            self.assertEqual(row['schema'], 'dsp-lab-thread-observation-contracts-v1')
            self.assertGreater(row['checks'], 20)
            self.assertEqual(row['callback_allocations'], 0)
            self.assertEqual(row['callback_frees'], 0)
            self.assertEqual(row['injected']['thread_id'], (1 << 60) + 37)
            self.assertEqual(row['injected']['cpu_id'], 17)
            self.assertIsNone(row['unavailable']['thread_id'])
            self.assertIsNone(row['unavailable']['cpu_id'])
            self.assertEqual(row['schedule']['thread_id'], 1234)
            self.assertEqual(row['schedule']['allowed_cpus'], [2, 65, 511])
            self.assertIsNone(row['failed_schedule']['allowed_cpus'])
            if platform.system() == 'Darwin':
                self.assertTrue(row['actual']['thread_id_valid'])
                self.assertFalse(row['actual']['cpu_id_valid'])
                self.assertIsNone(row['actual']['cpu_id'])
            self.assertFalse(row['performance_run'])
            self.assertTrue(row['single_bounded_sidecar'])
            self.assertEqual(row['sidecar_errors'], 3)
            sidecars = list(reports.glob('*-metadata.jsonl'))
            self.assertEqual(len(sidecars), 1)
            lines = sidecars[0].read_text().splitlines()
            self.assertEqual(len(lines), 1)
            self.assertEqual(json.loads(lines[0])['thread'], row['actual'])
            archive = Path(directory) / 'profiles.zip'
            with zipfile.ZipFile(archive, 'w') as zipped:
                for report in reports.iterdir():
                    zipped.write(report, 'Plugin/Profiles/' + report.name)
            parsed = read_profile_zip(archive, prefix='Plugin/Profiles')
            self.assertEqual(len(parsed['reports']), 2)
            self.assertTrue(all(x['member'].endswith('.json') for x in parsed['reports']))

    def test_example_uses_existing_clocks_and_json(self):
        with tempfile.TemporaryDirectory(prefix='thread observation example ') as directory:
            binary = Path(directory) / 'example'
            built = subprocess.run([*self.flags(), str(ROOT / 'examples/cpp_thread_observation.cpp'),
                                    '-o', str(binary)], capture_output=True, text=True, timeout=120)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            row = json.loads(ran.stdout)
            self.assertEqual(row['schema'], 'dsp-lab-thread-observation-example-v1')
            self.assertEqual(row['schedule']['thread_id'], row['thread']['thread_id'] or 0)
            self.assertFalse(row['performance_run'])


if __name__ == '__main__':
    unittest.main()
