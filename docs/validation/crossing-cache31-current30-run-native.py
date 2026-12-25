"""Two declared native qualification commands through DSP Lab run_case.

No performance measurement or ARM/device execution. Logs and actual completed
argv/exit receipts survive only after run_case's scratch cleanup returns.
"""
import json
import os
from pathlib import Path
import sys
import time
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import run_case

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation'


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def main():
    env = dict(os.environ)
    env['CXX'] = '/private/tmp/dsp-lab-magnitude25-tools/c++'
    env['CXXFLAGS'] = ''
    env['PYTHONDONTWRITEBYTECODE'] = '1'
    commands = (
        ('cache', [sys.executable, str(OUT / 'crossing-cache31-current30-native-capture.py')]),
        ('period', [sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'), '-p', 'test_runtime_period_hints.py', '-v']),
    )
    for name, command in commands:
        path = OUT / ('crossing-cache31-current30-native-' + name + '-process.json')
        log = OUT / ('crossing-cache31-current30-native-' + name + '.log')
        if path.exists() or log.exists():
            raise FileExistsError('Fresh named native stage only: ' + name)
        row = {'schema': 'crossing-cache31-current30-native-process-v1', 'stage': name,
               'argv': command, 'actual_completed_process_args': None, 'returncode': None,
               'started_unix': time.time(), 'finalized_after_run_case_cleanup': False,
               'CXX': ident(env['CXX']), 'CXXFLAGS': env['CXXFLAGS'], 'timed': False,
               'source': ident(ROOT / 'src/dsp_lab/include/dsp_lab/runtime_period_hints.hpp')}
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
            cache = OUT / 'crossing-cache31-current30-native-cache.json'
            if name == 'cache' and cache.is_file():
                row['result'] = ident(cache)
            write_json(path, row)
        if row['returncode'] != 0:
            raise SystemExit(row['returncode'] if row['returncode'] > 0 else 1)
        if row['actual_completed_process_args'] != command:
            raise ValueError('Actual qualification argv changed')
        print(path)


if __name__ == '__main__':
    main()
