"""Compile the optional bounded worker's contracts and complete guide example."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "c++")), "C++17 compiler unavailable")
class RTBoundedWorker(unittest.TestCase):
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

    def test_transport_lifecycle_errors_and_callback_allocations(self):
        with tempfile.TemporaryDirectory(prefix="rt-bounded-worker-") as directory:
            result = self.compile_and_run(ROOT / "tests/cpp/rt_bounded_worker_test.cpp",
                                          Path(directory) / "contracts")
        self.assertEqual(result, "bounded worker contracts passed; callback allocations/deletions 0/0\n")

    def test_documented_example(self):
        guide = (ROOT / "docs/api/bounded-worker.md").read_text()
        example = guide.split("```cpp\n", 1)[1].split("```", 1)[0]
        with tempfile.TemporaryDirectory(prefix="rt-bounded-worker-example-") as directory:
            source = Path(directory) / "example.cpp"
            source.write_text(example)
            self.assertEqual(self.compile_and_run(source, Path(directory) / "example"), "")

    def test_throwing_processor_is_rejected_at_compile_time(self):
        source_text = """#include <dsp_lab/rt_bounded_worker.hpp>
struct Throwing { bool operator()(const unsigned&, unsigned&) { return true; } };
int main() { dsp_lab::rt::BoundedWorker<unsigned, unsigned, Throwing, 1, 1> worker{Throwing{}}; }
"""
        with tempfile.TemporaryDirectory(prefix="rt-bounded-worker-reject-") as directory:
            source = Path(directory) / "throwing.cpp"
            source.write_text(source_text)
            result = subprocess.run([
                os.environ.get("CXX", "c++"), "-std=c++17", "-pthread", "-fsyntax-only",
                *shlex.split(os.environ.get("CXXFLAGS", "")),
                "-I" + str(ROOT / "src/dsp_lab/include"), str(source),
            ], capture_output=True, text=True, timeout=60)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("BoundedWorker processor must be", result.stderr)


if __name__ == "__main__":
    unittest.main()
