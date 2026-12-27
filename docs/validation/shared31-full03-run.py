"""Fixed offline full-suite gate for the corrected current30-based dev31 tree.

No performance claim, target execution, publication, or SDK mutation.
"""
import json
import os
from pathlib import Path
import sys
import time

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import run_case

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation/shared31-full03'


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def main():
    OUT.mkdir(exist_ok=False)
    command = [sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'), '-v']
    env = dict(os.environ, CXX='/private/tmp/dsp-lab-magnitude25-tools/c++',
               CXXFLAGS='', PYTHONDONTWRITEBYTECODE='1', PYTHONNOUSERSITE='1',
               PATH='/private/tmp/dsp-lab-magnitude25-tools:/private/tmp/fatstack-memory-tools-venv/lib/python3.13/site-packages/cmake/data/bin:' + os.environ['PATH'])
    path = OUT / 'unittest-process.json'
    log = OUT / 'unittest.log'
    row = {'schema': 'shared31-full03-unittest-v1', 'argv': command,
           'actual_completed_process_args': None, 'returncode': None,
           'started_unix': time.time(), 'timed': False,
           'finalized_after_run_case_cleanup': False,
           'environment': {key: env.get(key) for key in ('PATH', 'CXX', 'CXXFLAGS', 'PYTHONDONTWRITEBYTECODE', 'PYTHONNOUSERSITE', 'PYTHONPATH')},
           'compiler': ident(env['CXX']),
           'source': ident(ROOT / 'src/dsp_lab/provenance.py'),
           'tests': ident(ROOT / 'tests/test_artifact_snapshot.py'),
           'period_header': ident(ROOT / 'src/dsp_lab/include/dsp_lab/runtime_period_hints.hpp'),
           'neumaier_header': ident(ROOT / 'src/dsp_lab/include/dsp_lab/runtime_pitch_neumaier.hpp')}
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
        write_json(path, row)
    if row['actual_completed_process_args'] != command:
        raise ValueError('Actual full-suite argv changed')
    print(json.dumps(row))
    raise SystemExit(row['returncode'] if row['returncode'] >= 0 else 1)


if __name__ == '__main__':
    main()
