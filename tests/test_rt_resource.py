"""Compile the worker-owned resource contract and its documented example."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class RTResource(unittest.TestCase):
    def compile_and_run(self, source, directory):
        binary = directory / 'rt_resource'
        result = subprocess.run([
            os.environ.get('CXX', 'c++'), '-std=c++17', '-O2',
            '-Wall', '-Wextra', '-Werror', '-pedantic', '-pthread',
            *shlex.split(os.environ.get('CXXFLAGS', '')),
            *include_flags(), str(source), '-o', str(binary)
        ], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return subprocess.run([str(binary)], check=True, capture_output=True,
                              text=True, timeout=60).stdout

    def test_ownership_interleavings_and_audio_allocator(self):
        with tempfile.TemporaryDirectory(prefix='rt resource contracts ') as directory:
            result = self.compile_and_run(ROOT / 'tests/cpp/rt_resource_test.cpp', Path(directory))
        self.assertIn('rt resource contracts passed', result)
        self.assertIn('audio allocations/deletions 0/0', result)

    def test_documented_example(self):
        text = (ROOT / 'docs/RT_RESOURCE.md').read_text()
        example = text.split('```cpp\n', 1)[1].split('```', 1)[0]
        with tempfile.TemporaryDirectory(prefix='rt resource example ') as directory:
            path = Path(directory)
            source = path / 'example.cpp'
            source.write_text(example)
            self.assertEqual(self.compile_and_run(source, path), '')


if __name__ == '__main__':
    unittest.main()
