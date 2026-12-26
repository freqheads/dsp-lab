"""Exact opt-in crossing verification scratch; no timing or device claims."""
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import shutil
import subprocess
import unittest

from dsp_lab.cpp import compare_programs, get_include, include_flags
from dsp_lab.workspace import audio_workspace

ROOT = Path(__file__).resolve().parents[1]
OLD_SHA = 'f5789b9c6985c9503506ebba0308981fe7c0b24c1102579d720ff906c71dcacc'
RECORDS = '''// Caller-owned temporary verification storage. Capacity is in pair records.
// The storage is exclusive, writable and nonoverlapping for the whole call.
struct CrossingVerificationPair {
    double newest;
    double delayed;
};

struct CrossingVerificationScratch {
    CrossingVerificationPair* pairs = nullptr;
    std::size_t capacity = 0;
};

'''
ENTRY = '''    const CrossingPeriodResult& push(double sample) noexcept {
        return pushImpl(sample, {});
    }

    // No storage is retained. Null or capacity < configured maxComparisonPairs
    // uses the complete literal verifier, even if one candidate would fit.
    const CrossingPeriodResult& pushWithVerificationScratch(
        double sample, CrossingVerificationScratch scratch) noexcept {
        return pushImpl(sample, scratch);
    }

    bool prepared() const noexcept { return prepared_; }
    std::size_t historyCapacity() const noexcept { return ring_.size(); }
    const CrossingPeriodResult& result() const noexcept { return result_; }

private:
    const CrossingPeriodResult& pushImpl(double sample, CrossingVerificationScratch scratch) noexcept {
'''
DISPATCH = '''            if (config_.verifyWaveform) {
                if (scratch.pairs != nullptr && scratch.capacity >= config_.maxComparisonPairs)
                    verifyCached(candidate, scratch);
                else
                    verify(candidate);
            }
'''


def replace_once(text, current, old):
    if text.count(current) != 1:
        raise AssertionError('Unexpected source projection count: ' + current)
    return text.replace(current, old, 1)


def original_header():
    """Reverse only additive wiring; bind every original header byte to v29."""
    text = (get_include() / 'dsp_lab/runtime_period_hints.hpp').read_text()
    text = replace_once(text, RECORDS, '')
    text = replace_once(text, ENTRY, '    const CrossingPeriodResult& push(double sample) noexcept {\n')
    text = replace_once(text, '''        return result_;
    }

    static void validate''', '''        return result_;
    }

    bool prepared() const noexcept { return prepared_; }
    std::size_t historyCapacity() const noexcept { return ring_.size(); }
    const CrossingPeriodResult& result() const noexcept { return result_; }

private:
    static void validate''')
    for current, old in (
        ('acceptCrossing(scratch);', 'acceptCrossing();'),
        ('void acceptCrossing(CrossingVerificationScratch scratch)', 'void acceptCrossing()'),
        ('updateCandidates(scratch);', 'updateCandidates();'),
        ('void updateCandidates(CrossingVerificationScratch scratch)', 'void updateCandidates()'),
        (DISPATCH, '            if (config_.verifyWaveform) verify(candidate);\n'),
    ):
        text = replace_once(text, current, old)
    begin = text.index('    void verifyCached(')
    end = text.index('    CrossingPeriodConfig config_{};', begin)
    text = text[:begin] + text[end:]
    if hashlib.sha256(text.encode()).hexdigest() != OLD_SHA:
        raise AssertionError('Original v29 bodies/layout/config/defaults changed')
    return text


def flags(policy):
    result = ['-std=c++17', '-O2', '-fno-fast-math', '-Wall', '-Wextra', '-Werror', '-pedantic',
              *shlex.split(os.environ.get('CXXFLAGS', ''))]
    return result + (['-ffp-contract=off'] if policy == 'off' else [])


def run_contract(policy, *, corrupt=False):
    """Run the bounded in-process oracle in an owned disposable workspace."""
    from dsp_lab.provenance import sha256
    with audio_workspace() as scratch:
        reference = scratch / 'v29.hpp'
        reference.write_text(original_header())
        binary = scratch / 'crossing-cache-contract'
        command = [os.environ.get('CXX', 'c++'), *flags(policy), *include_flags(),
                   '-DDSP_LAB_CROSSING_REFERENCE_HEADER="' + reference.as_posix() + '"']
        if corrupt:
            command.append('-DDSP_LAB_TEST_CORRUPT_CROSSING_TRACE=1')
        command += [str(ROOT / 'tests/cpp/runtime_period_hints_cache_test.cpp'), '-o', str(binary)]
        built = subprocess.run(command, capture_output=True, text=True, timeout=120)
        if built.returncode:
            raise AssertionError(built.stdout + built.stderr)
        digest = sha256(binary)
        ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=120)
        return {'argv': command, 'binary_sha256': digest, 'build_diagnostics': built.stderr,
                'returncode': ran.returncode, 'stdout': ran.stdout, 'stderr': ran.stderr,
                'scratch_removed_on_return': True}


class CrossingCacheSource(unittest.TestCase):
    def test_exact_original_projection(self):
        original_header()


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class CrossingCacheContracts(unittest.TestCase):
    def test_complete_state_results_fp_and_lifecycle(self):
        for policy in ('default', 'off'):
            with self.subTest(policy=policy):
                report = run_contract(policy)
                self.assertEqual(report['returncode'], 0, report)
                record = json.loads(report['stdout'])
                self.assertIs(record['passed'], True, record)
                self.assertIs(record['timed'], False, record)
                self.assertGreater(record['push_calls'], 10000, record)
                self.assertGreater(record['state_checks'], 10000, record)
                self.assertGreater(record['fp_boundary_checks'], 10000, record)
                self.assertGreater(record['short_view_fits_candidates'], 0, record)
                if record['verification_uses_scratch']:
                    self.assertEqual(record['verification_backend'], 'cached', record)
                    self.assertGreater(record['scratch_positive_cases'], 0, record)
                    self.assertGreater(record['mixed_scratch_positive_cases'], 0, record)
                else:
                    self.assertEqual(record['verification_backend'], 'literal-gcc-fallback', record)
                    self.assertEqual(record['scratch_positive_cases'], 0, record)
                    self.assertEqual(record['mixed_scratch_positive_cases'], 0, record)
                expected_passes = 2 if platform.machine().lower() in ('arm64', 'aarch64') else 1
                self.assertEqual(record['fz_passes'], expected_passes, record)
                self.assertEqual(record['verifier_cases'], 8 * expected_passes, record)
                self.assertEqual(record['prepare_failure_controls'], 3 * expected_passes, record)
                self.assertEqual(record['processing_allocations'], 0, record)
                self.assertEqual(record['processing_frees'], 0, record)

    def test_inactive_candidate_bit_fault_is_detected(self):
        report = run_contract('default', corrupt=True)
        self.assertNotEqual(report['returncode'], 0, report)
        self.assertIn('normalizedDifference', report['stderr'])

    def test_unchanged_behavioral_fixture_against_v29(self):
        with audio_workspace() as scratch:
            frozen = scratch / 'include/dsp_lab'
            frozen.mkdir(parents=True)
            (frozen / 'runtime_period_hints.hpp').write_text(original_header())
            for policy in ('default', 'off'):
                with self.subTest(policy=policy):
                    report = compare_programs(ROOT / 'tests/cpp/runtime_period_hints_test.cpp',
                        [frozen.parent, get_include()], [get_include()],
                        compiler=os.environ.get('CXX', 'c++'), flags=flags(policy), timeout=120)
                    self.assertTrue(report['equal'], report)

    def test_runnable_example(self):
        with audio_workspace() as scratch:
            binary = scratch / 'example'
            built = subprocess.run([os.environ.get('CXX', 'c++'), *flags('default'), *include_flags(),
                str(ROOT / 'examples/cpp_crossing_verification_scratch.cpp'), '-o', str(binary)],
                capture_output=True, text=True, timeout=90)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True, timeout=30)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertEqual(json.loads(ran.stdout),
                {'samples': 2400, 'candidates': 4, 'scratch_pairs': 679, 'ready': True})


if __name__ == '__main__':
    unittest.main()
