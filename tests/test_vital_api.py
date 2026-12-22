"""Default isolation and explicit optional upstream SIMD contracts.

No dependency is fetched. Set DSP_LAB_TEST_VITAL_INCLUDE to the externally
supplied, reviewed Vital framework directory to exercise that optional backend.
"""
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import cmake_dir, get_include, vital_include_flags


ROOT = Path(__file__).resolve().parents[1]
VITAL = os.environ.get('DSP_LAB_TEST_VITAL_INCLUDE')
COMPILER = os.environ.get('CXX', 'c++')
CMAKE = os.environ.get('CMAKE', 'cmake')


@unittest.skipUnless(shutil.which(COMPILER), 'C++17 compiler unavailable')
class VitalRuntime(unittest.TestCase):
    def compile(self, source, binary, *flags):
        return subprocess.run([
            COMPILER, '-std=c++17', '-O2', '-ffp-contract=off',
            '-Wall', '-Wextra', '-Werror', '-pedantic',
            *shlex.split(os.environ.get('CXXFLAGS', '')),
            '-I' + str(get_include()), *flags, str(source), '-o', str(binary),
        ], capture_output=True, text=True, timeout=60)

    def test_default_header_does_not_require_or_enable_vital(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, binary = root/'default.cpp', root/'default'
            source.write_text('''#include <dsp_lab/runtime.hpp>
#if defined(VITAL_NEON) || defined(VITAL_SSE2) || defined(DSP_LAB_ENABLE_VITAL)
#error Vital leaked into the default runtime
#endif
int main() { return 0; }
''')
            result = self.compile(source, binary)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            subprocess.run([str(binary)], check=True, timeout=10)

    def test_direct_optional_header_requires_explicit_opt_in(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source, binary = root/'without-opt-in.cpp', root/'test'
            source.write_text('#include <dsp_lab/runtime_vital.hpp>\nint main() {}\n')
            result = self.compile(source, binary)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('requires explicit DSP_LAB_ENABLE_VITAL=1', result.stderr)

    @unittest.skipUnless(VITAL, 'External pinned Vital header not supplied')
    def test_external_header_pin_and_scalar_oracle(self):
        include = Path(VITAL).resolve()
        lock = json.loads((cmake_dir()/'vital-source-lock.json').read_text())
        digest = hashlib.sha256((include/'poly_values.h').read_bytes()).hexdigest()
        self.assertEqual(digest, lock['poly_values_sha256'])
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory)/'vital-test'
            result = self.compile(ROOT/'tests/cpp/vital_runtime_test.cpp', binary,
                                  *vital_include_flags(include))
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            subprocess.run([str(binary)], check=True, timeout=10)

    def test_python_setup_rejects_missing_or_unqualified_header(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            with self.assertRaisesRegex(ValueError, 'must contain'):
                vital_include_flags(root)
            source = root/'poly_values.h'
            content = '// not the pinned upstream\n'
            source.write_text(content)
            with self.assertRaisesRegex(ValueError, 'SHA256 mismatch'):
                vital_include_flags(root)
            self.assertEqual(source.read_text(), content)

    @unittest.skipUnless(shutil.which(CMAKE), 'CMake unavailable')
    def test_cmake_default_is_independent_and_bad_pin_is_rejected(self):
        with tempfile.TemporaryDirectory(prefix='dsp vital config ') as directory:
            root = Path(directory)
            (root/'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.16)
project(optional_vital LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
if(DSP_LAB_ENABLE_VITAL)
  if(NOT TARGET DSPLab::vital_runtime)
    message(FATAL_ERROR "Missing opt-in target")
  endif()
elseif(TARGET DSPLab::vital_runtime)
  message(FATAL_ERROR "Optional target leaked into default build")
endif()
''')
            base = [CMAKE, '-S', str(root), '-DDSPLab_DIR=' + str(cmake_dir())]
            env = dict(os.environ)
            default = subprocess.run(base + ['-B', str(root/'default'),
                                            '-DDSP_LAB_VITAL_INCLUDE_DIR=/missing'],
                                     env=env, capture_output=True, text=True, timeout=60)
            self.assertEqual(default.returncode, 0, default.stdout + default.stderr)
            (root/'poly_values.h').write_text('// deliberately unqualified header\n')
            rejected = subprocess.run(base + ['-B', str(root/'bad-pin'),
                '-DDSP_LAB_ENABLE_VITAL=ON', '-DDSP_LAB_VITAL_INCLUDE_DIR=' + str(root)],
                env=env, capture_output=True, text=True, timeout=60)
            self.assertNotEqual(rejected.returncode, 0)
            self.assertIn('SHA256 mismatch', rejected.stdout + rejected.stderr)

    @unittest.skipUnless(VITAL and shutil.which(CMAKE), 'External Vital header and CMake required')
    def test_cmake_build_rechecks_changed_external_header(self):
        with tempfile.TemporaryDirectory(prefix='dsp vital changed source ') as directory:
            root = Path(directory)
            include = root/'framework'
            include.mkdir()
            header = include/'poly_values.h'
            shutil.copyfile(Path(VITAL)/'poly_values.h', header)
            (root/'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.16)
project(changed_vital LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
''')
            configured = subprocess.run([CMAKE, '-S', str(root), '-B', str(root/'build'),
                '-DDSPLab_DIR=' + str(cmake_dir()), '-DDSP_LAB_ENABLE_VITAL=ON',
                '-DDSP_LAB_VITAL_INCLUDE_DIR=' + str(include)],
                capture_output=True, text=True, timeout=60)
            self.assertEqual(configured.returncode, 0, configured.stdout + configured.stderr)
            header.write_text(header.read_text() + '\n// unqualified replacement\n')
            # Ensure reconfiguration also detects the change on coarse-mtime filesystems.
            modified = header.stat().st_mtime + 2
            os.utime(header, (modified, modified))
            rebuilt = subprocess.run([CMAKE, '--build', str(root/'build')],
                                     capture_output=True, text=True, timeout=60)
            self.assertNotEqual(rebuilt.returncode, 0)
            self.assertIn('SHA256 mismatch', rebuilt.stdout + rebuilt.stderr)

    @unittest.skipUnless(VITAL and shutil.which(CMAKE), 'External Vital header and CMake required')
    def test_packaged_cmake_target_builds_example(self):
        with tempfile.TemporaryDirectory(prefix='dsp vital consumer ') as directory:
            root = Path(directory)
            (root/'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.16)
project(vital_consumer LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
add_executable(example "''' + (ROOT/'examples/cpp_vital_runtime.cpp').as_posix() + '''")
target_link_libraries(example PRIVATE DSPLab::vital_runtime)
target_include_directories(example PRIVATE "''' + root.as_posix() + '''")
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(example PRIVATE -Wall -Wextra -Werror -pedantic)
endif()
''')
            (root/'poly_values.h').write_text('#error Unverified shadow header selected\n')
            configured = subprocess.run([CMAKE, '-S', str(root), '-B', str(root/'build'),
                '-DDSPLab_DIR=' + str(cmake_dir()), '-DDSP_LAB_ENABLE_VITAL=ON',
                '-DDSP_LAB_VITAL_INCLUDE_DIR=' + str(Path(VITAL).resolve())],
                capture_output=True, text=True, timeout=60)
            self.assertEqual(configured.returncode, 0, configured.stdout + configured.stderr)
            built = subprocess.run([CMAKE, '--build', str(root/'build')],
                                   capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(root/'build/example')], check=True,
                                 capture_output=True, text=True, timeout=10)
            self.assertEqual(ran.stdout.strip(), '0 3 0 -4')
