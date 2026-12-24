"""Exercise cross-thread ownership of the bounded C++ queue."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "c++")), "C++17 compiler unavailable")
class RTSpscQueue(unittest.TestCase):
    def compile_and_run(self, source, binary):
        result = subprocess.run([
            os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-pthread",
            "-Wall", "-Wextra", "-Werror", "-pedantic",
            *shlex.split(os.environ.get("CXXFLAGS", "")),
            "-I" + str(ROOT / "src/dsp_lab/include"), str(source), "-o", str(binary),
        ], capture_output=True, text=True, timeout=60)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result.stdout

    def test_capacity_fifo_and_concurrent_payload_ownership(self):
        with tempfile.TemporaryDirectory(prefix="rt-spsc-queue-") as directory:
            result = self.compile_and_run(ROOT / "tests/cpp/rt_spsc_queue_test.cpp",
                                          Path(directory) / "contracts")
        self.assertEqual(result, "SPSC queue contracts passed\n")

    def test_documented_example(self):
        guide = (ROOT / "docs/RUNTIME_DSP.md").read_text()
        section = guide.split("## Bounded handoff between two threads", 1)[1]
        example = section.split("```cpp\n", 1)[1].split("```", 1)[0]
        with tempfile.TemporaryDirectory(prefix="rt-spsc-queue-example-") as directory:
            source = Path(directory) / "example.cpp"
            source.write_text(example)
            self.assertEqual(self.compile_and_run(source, Path(directory) / "example"), "")
