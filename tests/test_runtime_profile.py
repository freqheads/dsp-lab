"""Compile the diagnostic profiler and verify finite JSON reports and bounded IO."""
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags
ROOT=Path(__file__).resolve().parents[1]
@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++ compiler unavailable')
class RuntimeProfile(unittest.TestCase):
    def test_clocks_aggregation_lifecycle_and_audio_thread(self):
        with tempfile.TemporaryDirectory(prefix='profile contracts ') as folder:
            root=Path(folder);binary=root/'profile';reports=root/'reports';reports.mkdir()
            result=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-pthread',*shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),str(ROOT/'tests/cpp/runtime_profile_test.cpp'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(binary),str(reports)],capture_output=True,text=True,timeout=60)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            self.assertIn('audio allocations/deletes 0/0',result.stdout)
            files=list(reports.glob('*.json'));self.assertEqual(len(files),3)
            for file in files:
                data=json.loads(file.read_text(),parse_constant=lambda v:(_ for _ in ()).throw(ValueError(v)))
                self.assertEqual(data['schema'],1);self.assertFalse(data['overhead_subtracted'])
                self.assertGreater(data['queue_bytes'],0)
