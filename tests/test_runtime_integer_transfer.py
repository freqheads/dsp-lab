"""Paired ties-even transfer against an independent division oracle."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
# This is deliberately the source under test, not an installed older package.
INCLUDE = ROOT / "src/dsp_lab/include"
CXX = os.environ.get("CXX", "c++")


@unittest.skipUnless(shutil.which(CXX), "C++17 compiler unavailable")
class RuntimeIntegerTransfer(unittest.TestCase):
    def compile_and_run(self, flags):
        with tempfile.TemporaryDirectory(prefix="integer transfer ") as folder:
            binary = Path(folder) / "contracts"
            command = [CXX, "-std=c++17", "-O2", "-g", "-Wall", "-Wextra",
                       "-Werror", "-pedantic", *shlex.split(os.environ.get("CXXFLAGS", "")),
                       *flags, "-I", str(INCLUDE),
                       str(ROOT / "tests/cpp/runtime_integer_transfer_test.cpp"),
                       "-o", str(binary)]
            built = subprocess.run(command, capture_output=True, text=True, timeout=180)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=60)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertIn("1024 template combinations", run.stdout)

    def test_exact_all_bounds_and_widths(self):
        self.compile_and_run([])

    def test_optimized_undefined_behavior_sanitizer(self):
        self.compile_and_run(["-fsanitize=undefined", "-fno-sanitize-recover=all"])

    def test_native_scalar_fallback_without_neon(self):
        self.compile_and_run(["-U__ARM_NEON"])

    def test_invalid_template_bounds_fail_to_compile(self):
        for shift, bits, diagnostic in [(0, 16, "RightShift"), (33, 16, "RightShift"),
                                        (16, 0, "OutputBits"), (16, 33, "OutputBits")]:
            with self.subTest(shift=shift, bits=bits), tempfile.TemporaryDirectory() as folder:
                source = Path(folder) / "invalid.cpp"
                source.write_text('#include <dsp_lab/runtime_integer.hpp>\n'
                                  'int main() { (void)dsp_lab::runtime::'
                                  f'roundShiftEvenClampI64x2<{shift}, {bits}>({{}}); }}\n')
                built = subprocess.run([CXX, "-std=c++17",
                                        *shlex.split(os.environ.get("CXXFLAGS", "")), "-I", str(INCLUDE),
                                        "-fsyntax-only", str(source)],
                                       capture_output=True, text=True, timeout=30)
                self.assertNotEqual(built.returncode, 0)
                self.assertIn(f"{diagnostic} must be in [1, 32]", built.stderr)

    def test_runnable_example(self):
        with tempfile.TemporaryDirectory(prefix="integer transfer example ") as folder:
            binary = Path(folder) / "example"
            built = subprocess.run([CXX, "-std=c++17", "-O2",
                                    *shlex.split(os.environ.get("CXXFLAGS", "")), "-I", str(INCLUDE),
                                    str(ROOT / "examples/cpp_runtime_integer_transfer.cpp"),
                                    "-o", str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            self.assertEqual(run.stdout, "2 -2\n32767 -32768\n")
