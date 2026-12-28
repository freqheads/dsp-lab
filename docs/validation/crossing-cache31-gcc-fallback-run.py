"""Focused native checks for the GCC fallback source change; no GCC claim.

Reuse the existing five-test cache capture adapter and original eight-test
period-hints module. DSP Lab run_case and test-owned workspaces own cleanup.
"""
import importlib.util
import json
import os
from pathlib import Path
import sys
import time

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import run_case

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation'
PREFIX = 'crossing-cache31-gcc-fallback'


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def cache_child():
    source = OUT / 'crossing-cache31-current30-native-capture.py'
    spec = importlib.util.spec_from_file_location('cache31_existing_capture', source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.OUTPUT = OUT / (PREFIX + '-cache.json')
    module.main()


def main():
    env = dict(os.environ, CXX='/private/tmp/dsp-lab-magnitude25-tools/c++',
               CXXFLAGS='', PYTHONDONTWRITEBYTECODE='1', PYTHONNOUSERSITE='1',
               PATH='/private/tmp/dsp-lab-magnitude25-tools:' + os.environ['PATH'])
    sources = [
        'src/dsp_lab/include/dsp_lab/runtime_period_hints.hpp',
        'tests/cpp/runtime_period_hints_cache_test.cpp',
        'tests/test_runtime_period_hints_cache.py',
        'tests/cpp/runtime_period_hints_test.cpp',
        'tests/test_runtime_period_hints.py',
        'docs/api/period-hints.md',
        'docs/validation/crossing-cache31-current30-native-capture.py',
        'docs/validation/' + PREFIX + '-run.py',
    ]
    commands = (
        ('cache', [sys.executable, str(Path(__file__).resolve()), '--cache-child']),
        ('period', [sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'),
                    '-p', 'test_runtime_period_hints.py', '-v']),
    )
    for name, command in commands:
        path = OUT / (PREFIX + '-' + name + '-process.json')
        log = OUT / (PREFIX + '-' + name + '.log')
        if path.exists() or log.exists():
            raise FileExistsError('Fresh focused stage only: ' + name)
        row = {'schema': 'crossing-cache31-gcc-fallback-native-process-v1',
               'stage': name, 'argv': command, 'actual_completed_process_args': None,
               'returncode': None, 'started_unix': time.time(), 'timed': False,
               'finalized_after_run_case_cleanup': False,
               'environment': {key: env.get(key) for key in
                               ('PATH', 'CXX', 'CXXFLAGS', 'PYTHONDONTWRITEBYTECODE',
                                'PYTHONNOUSERSITE', 'PYTHONPATH')},
               'compiler_wrapper': ident(env['CXX']),
               'sources': {source: ident(ROOT / source) for source in sources},
               'scope': 'Native Clang focused tests only; GCC fallback awaits remote GCC CI; no timing or consumer admission.'}
        write_json(path, row)
        try:
            with log.open('w') as stream:
                completed = run_case(command, env=env, stdout=stream, stderr=stream)
            row.update(returncode=completed.returncode,
                       actual_completed_process_args=list(completed.args),
                       finalized_after_run_case_cleanup=True)
        except BaseException as error:
            row['error'] = repr(error)
            raise
        finally:
            row['ended_unix'] = time.time()
            if log.is_file():
                row['log'] = ident(log)
            result = OUT / (PREFIX + '-cache.json')
            if name == 'cache' and result.is_file():
                row['result'] = ident(result)
            write_json(path, row)
        if row['actual_completed_process_args'] != command:
            raise ValueError('Actual focused argv changed')
        print(json.dumps(row))
        if row['returncode'] != 0:
            raise SystemExit(row['returncode'] if row['returncode'] > 0 else 1)


if __name__ == '__main__':
    if sys.argv[1:] == ['--cache-child']:
        cache_child()
    elif sys.argv[1:]:
        raise SystemExit('Unexpected arguments')
    else:
        main()
