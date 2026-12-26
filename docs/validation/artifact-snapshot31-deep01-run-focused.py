"""Run the reviewed offline provenance/API check group through run_case."""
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
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1')
    commands = (
        ('tests', [sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'), '-p', 'test_artifact_snapshot.py', '-v']),
        ('archive', [sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'), '-p', 'test_archive.py', '-v']),
        ('atomic', [sys.executable, '-m', 'unittest', 'discover', '-s', str(ROOT / 'tests'), '-p', 'test_shared_tools.py', '-k', 'atomic_reports', '-v']),
        ('api-generate', [sys.executable, str(ROOT / 'tools/build_api_docs.py'), '--output', str(ROOT / 'docs')]),
        ('api-check', [sys.executable, str(ROOT / 'tools/build_api_docs.py'), '--output', str(ROOT / 'docs'), '--check']),
    )
    for name, command in commands:
        path = OUT / ('artifact-snapshot31-deep01-' + name + '-process.json')
        log = OUT / ('artifact-snapshot31-deep01-' + name + '.log')
        if path.exists() or log.exists():
            raise FileExistsError('Fresh focused stage required: ' + name)
        row = {'schema': 'artifact-snapshot31-deep01-focused-process-v1', 'stage': name,
               'argv': command, 'actual_completed_process_args': None,
               'returncode': None, 'started_unix': time.time(), 'timed': False,
               'finalized_after_run_case_cleanup': False,
               'source': ident(ROOT / 'src/dsp_lab/provenance.py'),
               'test_source': ident(ROOT / 'tests/test_artifact_snapshot.py')}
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
        if row['returncode'] != 0:
            raise SystemExit(row['returncode'] if row['returncode'] > 0 else 1)
        if row['actual_completed_process_args'] != command:
            raise ValueError('Actual focused-check argv changed')
        print(path)


if __name__ == '__main__':
    main()
