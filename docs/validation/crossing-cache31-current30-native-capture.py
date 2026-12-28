"""Retain the existing five-test cache contract's raw reports; no timing.

This adapter runs the unmodified maintained test module and captures the return
values its existing assertions already consume. DSP Lab owns compile/compare
and disposable workspaces. Root coordinates the execution window separately.
"""
import hashlib
import importlib.util
import json
from pathlib import Path
import platform
import sys
import time
import unittest
from unittest.mock import patch
from dsp_lab.provenance import write_json

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / 'docs/validation/crossing-cache31-current30-native-cache.json'


def main():
    if OUTPUT.exists():
        raise FileExistsError(OUTPUT)
    source = ROOT / 'tests/test_runtime_period_hints_cache.py'
    spec = importlib.util.spec_from_file_location('cache31_current30_existing_tests', source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    record = {'schema': 'crossing-cache31-current30-native-existing-tests-v1',
              'status': 'running', 'timed': False, 'passed': False,
              'platform': platform.platform(), 'python': sys.version,
              'test_source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
              'header_sha256': hashlib.sha256((ROOT / 'src/dsp_lab/include/dsp_lab/runtime_period_hints.hpp').read_bytes()).hexdigest(),
              'neumaier30_sha256': hashlib.sha256((ROOT / 'src/dsp_lab/include/dsp_lab/runtime_pitch_neumaier.hpp').read_bytes()).hexdigest(),
              'started_unix': time.time(), 'contracts': [], 'behavioral_comparisons': [],
              'scope': 'Native exact compiled kernel/default/null/short/mixed/state/FP/lifecycle and existing example assertions only; no consumer, ARM execution, callback or throughput admission.'}
    contract = module.run_contract
    comparison = module.compare_programs

    def capture_contract(policy, *, corrupt=False):
        row = contract(policy, corrupt=corrupt)
        entry = {'policy': policy, 'injected_bit_fault': corrupt, 'report': row,
                 'compile_exit_evidence': 'Existing run_contract raises on every nonzero build returncode; this returned report follows its zero-returncode guard.',
                 'cleanup_evidence': 'Existing audio_workspace exits before run_contract returns.'}
        if not corrupt and row['returncode'] == 0:
            entry['functional'] = json.loads(row['stdout'])
        record['contracts'].append(entry)
        write_json(OUTPUT, record)
        return row

    def capture_comparison(*args, **kwargs):
        row = comparison(*args, **kwargs)
        record['behavioral_comparisons'].append(row)
        write_json(OUTPUT, record)
        return row

    try:
        with patch.object(module, 'run_contract', capture_contract), patch.object(module, 'compare_programs', capture_comparison):
            suite = unittest.defaultTestLoader.loadTestsFromModule(module)
            result = unittest.TextTestRunner(verbosity=2).run(suite)
        record.update(tests_run=result.testsRun, failures=len(result.failures),
                      errors=len(result.errors), skipped=len(result.skipped),
                      passed=result.wasSuccessful(), status='passed' if result.wasSuccessful() else 'failed')
    except BaseException as error:
        record.update(status='failed', passed=False, error=repr(error))
        raise
    finally:
        record['ended_unix'] = time.time()
        write_json(OUTPUT, record)
    if not record['passed']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
