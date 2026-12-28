"""Exact replay-order qualification against the hash-bound original dev29 owner.

The reference changes namespace only after its original bytes are verified.
The C++ fixture compares owned high/low/count/history/energy state directly;
public current queries are never replaced with forced flushes.
"""
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.cpp import get_include, include_flags
from dsp_lab.provenance import sha256, write_json
from test_runtime_neumaier_soa_twosum import interleave29_header


ROOT = Path(__file__).resolve().parents[1]
ORIGINAL_SHA = '2441ee734764c91404fcaf3100ee61dd1a41e434864dd92a015908914ded48b8'
POLICIES = ('default', 'off', 'fast')


def reference_header():
    text = interleave29_header((get_include() / 'dsp_lab/runtime_pitch_neumaier.hpp').read_text())
    if hashlib.sha256(text.encode()).hexdigest() != ORIGINAL_SHA:
        raise AssertionError('The independent reference is not the original dev29 header')
    marker = 'namespace dsp_lab::runtime {'
    if text.count(marker) != 1:
        raise AssertionError('Unexpected original namespace boundary')
    return text.replace(marker, 'namespace dsp_lab::runtime29 {\nusing namespace dsp_lab::runtime;', 1)


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class NeumaierInterleaveContracts(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.receipt = None
        cls.receipt_path = os.environ.get('DSP_LAB_INTERLEAVE_RECEIPT')
        if cls.receipt_path:
            launch = shutil.which(os.environ.get('CXX', 'c++'))
            compiler = Path(launch).resolve(strict=True)
            version = subprocess.run([launch, '--version'], capture_output=True, text=True, timeout=30)
            paths = [ROOT / 'tests/test_runtime_neumaier_interleave.py',
                     ROOT / 'tests/cpp/runtime_neumaier_interleave_test.cpp',
                     ROOT / 'tests/cpp/runtime_neumaier_contracts.cpp',
                     ROOT / 'tests/cpp/runtime_neumaier_negative_repair_access.hpp',
                     ROOT / 'tests/test_runtime_neumaier_soa_twosum.py',
                     ROOT / 'examples/cpp_neumaier_interleave.cpp',
                     get_include() / 'dsp_lab/runtime_pitch_neumaier.hpp',
                     get_include() / 'dsp_lab/runtime_pitch.hpp']
            cls.receipt = {
                'schema': 'dsp-lab-interleaved-backend5-native-test-receipt-v1',
                'scope': 'correctness/state/FP/allocation tests; no callback or throughput admission',
                'compiler': {'launch': launch, 'resolved': str(compiler), 'sha256': sha256(compiler),
                             'version_argv': [launch, '--version'], 'version_exit': version.returncode,
                             'version_stdout': version.stdout, 'version_stderr': version.stderr},
                'python': {'path': os.path.realpath(os.sys.executable),
                           'sha256': sha256(os.sys.executable), 'version': os.sys.version},
                'environment': {name: os.environ.get(name) for name in
                                ('PATH', 'CXX', 'CXXFLAGS', 'PYTHONPATH', 'PYTHONDONTWRITEBYTECODE')},
                'platform_machine': platform.machine(),
                'source_hashes': {str(path): sha256(path) for path in paths},
                'original29_header_sha256': ORIGINAL_SHA,
                'commands': [],
            }
            if platform.system() == 'Darwin':
                for label, argv in (
                        ('xcrun_selected_clang', ['xcrun', '--find', 'clang++']),
                        ('sdk', ['xcrun', '--show-sdk-path'])):
                    result = subprocess.run(argv, capture_output=True, text=True, timeout=30)
                    row = {'argv': argv, 'returncode': result.returncode,
                           'stdout': result.stdout, 'stderr': result.stderr}
                    if label == 'xcrun_selected_clang' and result.returncode == 0:
                        selected = Path(result.stdout.strip()).resolve(strict=True)
                        row.update(resolved=str(selected), sha256=sha256(selected))
                    cls.receipt['compiler'][label] = row
                native = Path('/usr/bin/c++').resolve(strict=True)
                cls.receipt['compiler']['native_launch'] = {'resolved': str(native), 'sha256': sha256(native)}
            cls.save_receipt()

    @classmethod
    def save_receipt(cls):
        if cls.receipt is not None:
            write_json(cls.receipt_path, cls.receipt)

    def invoke(self, argv, *, input=None, timeout=120, kind='command', artifact=None):
        result = subprocess.run(argv, input=input, capture_output=True, text=True, timeout=timeout)
        if self.receipt is not None:
            row = {'kind': kind, 'argv': [str(value) for value in argv], 'returncode': result.returncode,
                   'stdout': result.stdout, 'stderr': result.stderr}
            if input is not None:
                row['stdin_sha256'] = hashlib.sha256(input.encode()).hexdigest()
            if artifact is not None and Path(artifact).is_file():
                row['artifact_sha256_before_cleanup'] = sha256(artifact)
            type(self).receipt['commands'].append(row)
            type(self).save_receipt()
        return result

    def flags(self, policy='default'):
        flags = ['-std=c++17', '-O2', '-fno-fast-math', '-Wall', '-Wextra', '-Werror', '-pedantic',
                 *shlex.split(os.environ.get('CXXFLAGS', ''))]
        if policy != 'default':
            flags += ['-ffp-contract=' + policy]
        return flags

    def build(self, source, binary, policy='default', extra=(), overlay=None):
        includes = ([] if overlay is None else ['-I' + str(overlay)]) + include_flags()
        result = self.invoke([os.environ.get('CXX', 'c++'), *self.flags(policy), *extra, *includes,
                              str(source), '-o', str(binary)], kind='build-' + policy, artifact=binary)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_original29_state_queries_frontiers_lifecycle_and_fp(self):
        with tempfile.TemporaryDirectory(prefix='neumaier interleave contracts ') as directory:
            root = Path(directory)
            (root / 'dsp_lab').mkdir()
            (root / 'dsp_lab/runtime_pitch_neumaier29.hpp').write_text(reference_header())
            for policy in POLICIES:
                with self.subTest(policy=policy):
                    binary = root / policy
                    self.build(ROOT / 'tests/cpp/runtime_neumaier_interleave_test.cpp', binary,
                               policy, overlay=root)
                    ran = self.invoke([str(binary)], timeout=180, kind='direct-state-' + policy,
                                      artifact=binary)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    record = json.loads(ran.stdout)
                    self.assertEqual(record['failures'], 0, record)
                    self.assertGreater(record['queries'], 10000)
                    self.assertEqual(record['pending_seen'], [True] * 8)
                    self.assertEqual(record['forced_flush_seen'], [True] * 8)
                    self.assertEqual(record['tiny_window_pending_seen'], [[True] * 8, [True] * 8])
                    self.assertEqual(record['full_rate'], 44100)
                    self.assertEqual((record['full_window'], record['full_cadence']), (704, 29))
                    self.assertEqual(record['drift_samples'], 150000)
                    self.assertEqual(record['processing_allocations'], 0)
                    self.assertEqual(record['processing_frees'], 0)
                    self.assertEqual(record['candidate_bytes'], record['original_bytes'])
                    self.assertEqual(record['candidate_alignment'], record['original_alignment'])
                    self.assertEqual(record['requested_replay'], 1)
                    self.assertEqual(record['requested_backend'], 5)
                    arm = platform.machine().lower() in ('aarch64', 'arm64')
                    self.assertEqual(record['compiled_backend'], 2 if arm else 0)
                    self.assertEqual(record['compiled_replay'], 1 if arm else 0)
                    self.assertEqual(record['native_arm_fz_scopes'], 2 if arm else 0)
            # Deliberately perturb a retained low component: exact state coverage
            # must detect it even when the main sum or public pitch is unchanged.
            fault = root / 'fault'
            self.build(ROOT / 'tests/cpp/runtime_neumaier_interleave_test.cpp', fault,
                       extra=['-DDSP_LAB_INTERLEAVE_TEST_CORRUPT=1'], overlay=root)
            ran = self.invoke([str(fault)], timeout=180, kind='intentional-low-component-fault', artifact=fault)
            self.assertNotEqual(ran.returncode, 0)
            self.assertGreater(json.loads(ran.stdout)['failures'], 0)
            self.assertIn('DIFFERENCE', ran.stderr)

    def test_existing_independent_mathematical_contracts(self):
        # Reuse the original oracle/drift/lifecycle/allocation contract bodies.
        # Only their selected owner alias changes; no second oracle is invented.
        source = (ROOT / 'tests/cpp/runtime_neumaier_contracts.cpp').read_text()
        start = source.index('using RollingYin=dsp_lab::runtime::NeumaierRollingYin<')
        end = source.index('using dsp_lab::runtime::RollingYinConfig;', start)
        source = source[:start] + (
            'using RollingYin=dsp_lab::runtime::NeumaierRollingYin<\n'
            ' dsp_lab::runtime::RollingYinBackend::neon4SoATwoSumInterleaved4,\n'
            ' dsp_lab::runtime::RollingYinLagUpdate::deferred8,\n'
            ' dsp_lab::runtime::RollingYinStartupLagUpdate::deferred8>;\n') + source[end:]
        with tempfile.TemporaryDirectory(prefix='neumaier interleave original oracle ') as directory:
            root = Path(directory)
            staged = root / 'original-contracts-interleaved.cpp'
            staged.write_text(source)
            for policy in POLICIES:
                with self.subTest(policy=policy):
                    binary = root / policy
                    self.build(staged, binary, policy)
                    ran = self.invoke([str(binary)], timeout=180, kind='existing-oracle-' + policy,
                                      artifact=binary)
                    self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
                    for name in ('configuration', 'oracle', 'reset', 'cadence', 'moves', 'signals',
                                 'drift', 'allocation'):
                        self.assertIn(name + ' passed', ran.stdout)

    def test_appended_backend_guards_preserve_existing_requests(self):
        prefix = '#include <dsp_lab/runtime_pitch_neumaier.hpp>\nnamespace rt=dsp_lab::runtime;\n'
        rows = (
            ('scalar', 'eager', 'eager', True),
            ('neon4', 'deferred8', 'deferred8', True),
            ('neon4TwoSum', 'eager', 'eager', True),
            ('neon4SoA', 'deferred8', 'deferred8', True),
            ('neon4SoATwoSum', 'deferred8', 'deferred8', True),
            ('neon4SoATwoSumInterleaved4', 'deferred8', 'deferred8', True),
            ('static_cast<rt::RollingYinBackend>(6)', 'deferred8', 'deferred8', False),
            ('neon4SoATwoSumInterleaved4', 'eager', 'eager', False),
            ('neon4SoATwoSumInterleaved4', 'deferred8', 'eager', False),
            ('neon4SoATwoSumInterleaved4', 'eager', 'deferred8', False),
        )
        for backend, update, startup, valid in rows:
            with self.subTest(backend=backend, update=update, startup=startup):
                backend = backend if backend.startswith('static_cast') else 'rt::RollingYinBackend::' + backend
                source = prefix + (
                    'static_assert(sizeof(rt::NeumaierRollingYin<' + backend +
                    ',rt::RollingYinLagUpdate::' + update + ',rt::RollingYinStartupLagUpdate::' + startup +
                    '>)>0);\n')
                built = self.invoke([os.environ.get('CXX', 'c++'), *self.flags(), *include_flags(),
                                     '-fsyntax-only', '-x', 'c++', '-'], input=source, timeout=60,
                                    kind='policy-valid' if valid else 'policy-intentional-rejection')
                if valid:
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                else:
                    self.assertNotEqual(built.returncode, 0)
                    self.assertIn('static assertion', built.stderr)

    def test_runnable_explicit_interleaved_example(self):
        with tempfile.TemporaryDirectory(prefix='neumaier interleave example ') as directory:
            binary = Path(directory) / 'example'
            self.build(ROOT / 'examples/cpp_neumaier_interleave.cpp', binary)
            ran = self.invoke([str(binary)], timeout=30, kind='runnable-example', artifact=binary)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            record = json.loads(ran.stdout)
            self.assertEqual(record['requested_replay'], 1)
            self.assertEqual(record['first_ready'], record['required_history'])
            self.assertLessEqual(record['maximum_pending'], 7)


if __name__ == '__main__':
    unittest.main()
