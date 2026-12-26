"""Final fixed API/whitespace/patch replay checks in owned scratch."""
import json
import os
from pathlib import Path
import re
import sys
import tarfile
import time

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation/shared31-hygiene01'
BASE = '3899aa593cbab81867d9a358a6d928b57a76e8dd'
PATCHES = ('crossing-cache31-current30-port.patch', 'artifact-snapshot31-deep01-source.patch')


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def main():
    OUT.mkdir(exist_ok=False)
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1', PYTHONNOUSERSITE='1')
    scope = {'schema': 'shared31-hygiene01-scope-v1', 'base': BASE, 'timed': False,
             'outer_workspace': None, 'outer_workspace_removed': False,
             'patches': [ident(ROOT / 'docs/validation' / name) for name in PATCHES],
             'stages': []}
    work = None

    def run(name, command, binary_output=None):
        command = [str(arg) for arg in command]
        path = OUT / (name + '-process.json')
        log = OUT / (name + '.log')
        row = {'schema': 'shared31-hygiene01-process-v1', 'stage': name, 'argv': command,
               'actual_completed_process_args': None, 'returncode': None,
               'started_unix': time.time(), 'timed': False,
               'finalized_after_run_case_cleanup': False}
        write_json(path, row)
        try:
            with log.open('w') as stream:
                if binary_output is None:
                    completed = run_case(command, env=env, stdout=stream, stderr=stream)
                else:
                    with binary_output.open('wb') as artifact:
                        completed = run_case(command, env=env, stdout=artifact, stderr=stream)
                    row['binary_output_before_cleanup'] = ident(binary_output)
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
            scope['stages'].append(ident(path))
            write_json(OUT / 'scope.json', scope)
        if row['actual_completed_process_args'] != command:
            raise ValueError('Actual hygiene argv changed')
        if row['returncode'] != 0:
            raise RuntimeError(name + ' failed with actual return code ' + str(row['returncode']))
        print(name, flush=True)

    try:
        run('api-check', [sys.executable, ROOT / 'tools/build_api_docs.py', '--output', ROOT / 'docs', '--check'])
        run('diff-check', ['git', '-C', ROOT, 'diff', '--check'])
        with audio_workspace() as work:
            scope['outer_workspace'] = str(work)
            archive, source = work / 'base.tar', work / 'source'
            source.mkdir()
            run('base-archive', ['git', '-C', ROOT, 'archive', '--format=tar', BASE], binary_output=archive)
            with tarfile.open(archive) as tar:
                tar.extractall(source, filter='data')
            names = set()
            for index, name in enumerate(PATCHES):
                patch = ROOT / 'docs/validation' / name
                names.update(re.findall(r'^\+\+\+ b/(.+)$', patch.read_text(), re.MULTILINE))
                run('patch' + str(index + 1) + '-check', ['git', '-C', source, 'apply', '--check', patch])
                run('patch' + str(index + 1) + '-apply', ['git', '-C', source, 'apply', patch])
            scope['replayed_files'] = {}
            for name in sorted(names):
                assert (source / name).read_bytes() == (ROOT / name).read_bytes(), name
                scope['replayed_files'][name] = sha256(source / name)
            scope['patch_replay_equals_current_source'] = True
            scope['neumaier_header'] = ident(ROOT / 'src/dsp_lab/include/dsp_lab/runtime_pitch_neumaier.hpp')
            assert scope['neumaier_header']['sha256'] == '50184ad11b2b6bd6d9a0a4125cbb81d50d41a5463f4d1c113907abdc2a28782c'
            scope['status'] = 'pass'
    except BaseException as error:
        scope['error'] = repr(error)
        scope['status'] = 'fail'
        raise
    finally:
        scope['outer_workspace_removed'] = work is not None and not work.exists()
        scope['finalized_after_outer_cleanup'] = True
        write_json(OUT / 'scope.json', scope)
    print(json.dumps({'status': scope['status'], 'cleanup': scope['outer_workspace_removed']}))


if __name__ == '__main__':
    main()
