"""Explicit heap setup preserves old/default math and bounded setup ownership."""
from pathlib import Path
import json
import os
import resource
import shlex
import shutil
import subprocess
import unittest

from dsp_lab.cpp import compare_git_revision, compare_programs
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT/'src/dsp_lab/include'
REFERENCE = 'a78841f89c93baeea496ae19b5ce8a5354c995ee'
TRACE = ROOT/'tests/cpp/runtime_heap_staged_setup_trace.cpp'
CONTRACT = TRACE.with_name('runtime_heap_staged_setup_contract_test.cpp')
CXX = os.environ.get('CXX', 'c++')


def record(label, value):
    destination = os.environ.get('DSP_LAB_SETUP_STACK_EVIDENCE')
    if destination:
        path = Path(destination)
        path.mkdir(parents=True, exist_ok=True)
        target = path/(label+'.json')
        if target.exists():
            raise ValueError('Refusing to replace an existing setup-stack result: '+str(target))
        write_json(target, value)


def flags(contraction):
    return ['-std=c++17', '-O2', '-fno-fast-math', '-pthread', '-D_GNU_SOURCE=1',
            *([] if contraction == 'production' else ['-ffp-contract=off']),
            *shlex.split(os.environ.get('CXXFLAGS', ''))]


@unittest.skipUnless(shutil.which(CXX), 'C++17 compiler unavailable')
class HeapStagedSetup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.previous_core = resource.getrlimit(resource.RLIMIT_CORE)
        resource.setrlimit(resource.RLIMIT_CORE, (0, cls.previous_core[1]))

    @classmethod
    def tearDownClass(cls):
        resource.setrlimit(resource.RLIMIT_CORE, cls.previous_core)

    def test_old_default_and_heap_complete_streams(self):
        for contraction in ['production', 'off']:
            label = 'streams-'+contraction
            report = dict(scope='complete deterministic kernel streams, no performance/device claim',
                          source_sha256=sha256(TRACE), reference_commit=REFERENCE)
            try:
                original = compare_git_revision(TRACE, ROOT, REFERENCE,
                    source_paths=['src/dsp_lab/include'], include_subdirs=['src/dsp_lab/include'],
                    compiler=CXX, flags=flags(contraction), timeout=120)
                report['original_vs_current_default'] = original
                self.assertTrue(original['equal'], original)
                optional = compare_programs(TRACE, [INCLUDE], [INCLUDE], compiler=CXX,
                    flags=flags(contraction), candidate_flags=[*flags(contraction), '-DDSP_LAB_TEST_HEAP_SETUP=1'],
                    timeout=120)
                report['current_default_vs_heap'] = optional
                self.assertTrue(optional['equal'], optional)
                self.assertGreater(optional['variants'][0]['bytes'], 20_000_000)
                report['status'] = 'exact_complete_streams'
            except BaseException as error:
                report.update(status='failed', error=repr(error))
                if isinstance(error, subprocess.CalledProcessError):
                    report.update(failed_argv=list(map(str, error.cmd)), returncode=error.returncode,
                                  stdout=repr(error.stdout), stderr=repr(error.stderr))
                raise
            finally:
                record(label, report)

    def test_failure_transactions_and_controlled_small_stack(self):
        for contraction in ['production', 'off']:
            report = dict(source_sha256=sha256(CONTRACT), scope='allocation/lifecycle and setup-only stack; no SDK, worker or performance')
            try:
                with audio_workspace() as scratch:
                    binary = scratch/'setup-contract'
                    command = [CXX, *flags(contraction), '-Wall', '-Wextra', '-Werror',
                               '-fstack-usage', '-I'+str(INCLUDE), str(CONTRACT), '-o', str(binary)]
                    built = subprocess.run(command, capture_output=True, text=True, timeout=120)
                    report['build'] = dict(argv=command, returncode=built.returncode, stdout=built.stdout, stderr=built.stderr)
                    built.check_returncode()
                    report['binary_sha256'] = sha256(binary)
                    report['stack_usage'] = {p.name: p.read_text() for p in scratch.rglob('*.su')}
                    self.assertTrue(report['stack_usage'], 'Compiler stack usage output missing')
                    report['runs'] = []
                    for arguments in [[], ['--small-stack']]:
                        ran = subprocess.run([str(binary), *arguments], capture_output=True, text=True, timeout=120)
                        report['runs'].append(dict(arguments=arguments, returncode=ran.returncode, stdout=ran.stdout, stderr=ran.stderr))
                        ran.check_returncode()
                        result = json.loads(ran.stdout)
                        self.assertTrue(result['pass'])
                        self.assertFalse(result['performance_measured'])
                        if arguments:
                            self.assertEqual(result['requested_stack_bytes'], 491520)
                            self.assertEqual(result['configured_stack_bytes'], 491520)
                            self.assertEqual(result['observed_stack_cap_bytes'], 507904)
                            self.assertGreater(result['observed_stack_bytes'], 0)
                            self.assertLessEqual(result['observed_stack_bytes'], 507904)
                            self.assertFalse(result['sdk_executed'])
                report.update(status='contracts_and_controlled_setup_passed', owned_workspace_removed=not scratch.exists())
            except BaseException as error:
                report.update(status='failed', error=repr(error))
                if isinstance(error, subprocess.CalledProcessError):
                    report.update(failed_argv=list(map(str, error.cmd)), returncode=error.returncode,
                                  stdout=repr(error.stdout), stderr=repr(error.stderr))
                raise
            finally:
                record('contracts-'+contraction, report)


if __name__ == '__main__':
    unittest.main()
