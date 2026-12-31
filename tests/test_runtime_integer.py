"""Independent exact signed integer arithmetic and UB-sanitized contracts."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import include_flags

ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(shutil.which(os.environ.get("CXX", "c++")), "C++17 compiler unavailable")
class RuntimeInteger(unittest.TestCase):
    def compile_and_run(self, flags):
        with tempfile.TemporaryDirectory(prefix="integer runtime ") as folder:
            binary = Path(folder) / "contracts"
            command = [os.environ.get("CXX", "c++"), "-std=c++17", "-O2", "-g",
                       "-Wall", "-Wextra", "-Werror", "-pedantic",
                       *shlex.split(os.environ.get("CXXFLAGS", "")), *flags,
                       *include_flags(), str(ROOT / "tests/cpp/runtime_integer_test.cpp"),
                       "-o", str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            details = run.stdout + run.stderr
            if run.returncode:
                # Keep the original failure authoritative. A separately built
                # diagnostic translation unit may change optimizer context.
                diagnostic = binary.with_name('diagnostic-contracts')
                debug_command = [*command[:-2], '-DDSP_LAB_DIAGNOSTIC_INTEGER_TEST=1',
                                 '-o', str(diagnostic)]
                debug_build = subprocess.run(debug_command, capture_output=True, text=True, timeout=60)
                details += '\nSeparate diagnostic build:\n' + debug_build.stdout + debug_build.stderr
                if debug_build.returncode == 0:
                    debug_run = subprocess.run([str(diagnostic)], capture_output=True, text=True, timeout=30)
                    details += '\nSeparate diagnostic run (original still fails):\n' + debug_run.stdout + debug_run.stderr
            self.assertEqual(run.returncode, 0, details)
            self.assertIn("integer runtime contracts passed: 104335 cases", run.stdout)

    def test_exact_portable_and_native(self):
        self.compile_and_run([])

    def test_undefined_behavior_sanitizer(self):
        self.compile_and_run(["-fsanitize=undefined", "-fno-sanitize-recover=all"])

    def test_native_scalar_fallback_without_neon(self):
        self.compile_and_run(["-U__ARM_NEON"])

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix="integer example ") as folder:
            binary = Path(folder) / "example"
            built = subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-O2",
                                    *shlex.split(os.environ.get("CXXFLAGS", "")),
                                    *include_flags(), str(ROOT / "examples/cpp_runtime_integer.cpp"),
                                    "-o", str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, "4194304 -4194312\n")
