"""Fixed local build/wheel-install/resource gate; no network or shared-env edits."""
import json
import os
from pathlib import Path
import shutil
import sys
import tarfile
import time

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation/shared31-package01'
PATTERNS = ('include/dsp_lab/*.hpp', 'cmake/*.cmake', 'cmake/*.json',
            'browser_runtime/*.mjs', 'firmware/backends/*.cpp')
CMAKE = '/private/tmp/fatstack-memory-tools-venv/lib/python3.13/site-packages/cmake/data/bin/cmake'
CXX = '/private/tmp/dsp-lab-magnitude25-tools/c++'


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def main():
    OUT.mkdir(exist_ok=False)
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE='1', PYTHONNOUSERSITE='1', PIP_NO_CACHE_DIR='1')
    env.pop('PYTHONPATH', None)
    env.pop('PYTHONHOME', None)
    scope = {'schema': 'shared31-package01-scope-v1', 'timed': False,
             'outer_workspace': None, 'outer_workspace_removed': False,
             'python': ident(sys.executable), 'cmake': ident(CMAKE),
             'compiler': ident(CXX), 'stages': []}
    work = None

    def run(name, command):
        command = [str(arg) for arg in command]
        path = OUT / (name + '-process.json')
        log = OUT / (name + '.log')
        row = {'schema': 'shared31-package01-process-v1', 'stage': name, 'argv': command,
               'actual_completed_process_args': None, 'returncode': None,
               'started_unix': time.time(), 'timed': False,
               'finalized_after_run_case_cleanup': False}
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
            scope['stages'].append(ident(path))
            write_json(OUT / 'scope.json', scope)
        if row['actual_completed_process_args'] != command:
            raise ValueError('Actual package qualification argv changed')
        if row['returncode'] != 0:
            raise RuntimeError(name + ' failed with actual return code ' + str(row['returncode']))
        print(name, flush=True)

    def ignored(folder, names):
        result = {name for name in names if name in ('.git', 'build', 'dist', '__pycache__') or name.endswith('.egg-info')}
        if Path(folder) == ROOT / 'docs/validation':
            result.update(name for name in names if name.startswith(('shared31-full', 'shared31-cmake', 'shared31-package')))
        return result

    try:
        with audio_workspace() as work:
            scope['outer_workspace'] = str(work)
            source, dist, venv = work / 'source', work / 'dist', work / 'wheel-env'
            shutil.copytree(ROOT, source, ignore=ignored, symlinks=True)
            assert not (source / '.git').exists()
            assert not (source / 'docs/validation/shared31-package01').exists()
            scope['copy_excludes'] = ['.git', 'build', 'dist', '__pycache__', '*.egg-info', 'docs/validation/shared31-{full,cmake,package}*']
            run('build', [sys.executable, '-m', 'build', '--no-isolation', '--outdir', dist, source])
            wheels, sdists = list(dist.glob('*.whl')), list(dist.glob('*.tar.gz'))
            assert len(wheels) == len(sdists) == 1, (wheels, sdists)
            scope['wheel'] = ident(wheels[0])
            scope['sdist'] = ident(sdists[0])
            with tarfile.open(sdists[0], 'r:gz') as archive:
                members = archive.getnames()
                prefix = members[0].split('/')[0] + '/'
                names = {name.removeprefix(prefix) for name in members}
                expected_headers = {str(path.relative_to(ROOT)) for path in (ROOT / 'src/dsp_lab/include/dsp_lab').glob('*.hpp')}
                assert len(expected_headers) == 59
                assert expected_headers <= names
                for name in sorted(expected_headers) + ['tests/test_artifact_snapshot.py', 'src/dsp_lab/provenance.py', 'examples/cpp_crossing_verification_scratch.cpp', 'examples/cpp_neumaier_interleave.cpp']:
                    assert name in names, name
                    assert archive.extractfile(prefix + name).read() == (ROOT / name).read_bytes(), name
                scope['sdist_member_count'] = len(members)
                scope['sdist_required_resources_equal'] = True
                scope['sdist_header_hashes_equal'] = 59
            resources = {str(path.relative_to(ROOT / 'src/dsp_lab')): sha256(path)
                         for pattern in PATTERNS for path in (ROOT / 'src/dsp_lab').glob(pattern)}
            expected = OUT / 'expected-resources.json'
            write_json(expected, {'resources': resources,
                'python_sources': {name: sha256(ROOT / 'src/dsp_lab' / name)
                                   for name in ('__init__.py', 'provenance.py', 'cpp.py')}})
            scope['expected_resources'] = ident(expected)
            run('venv', [sys.executable, '-m', 'venv', venv])
            python = venv / 'bin/python'
            run('install-wheel', [python, '-I', '-m', 'pip', 'install', '--no-index', '--no-deps', '--no-cache-dir', wheels[0]])
            run('resources-base-import', [python, '-I', ROOT / 'docs/validation/shared31-package01-check.py', expected])
            run('installed-helper', [python, '-I', '-m', 'unittest', 'discover', '-s', ROOT / 'tests', '-p', 'test_artifact_snapshot.py', '-v'])
            run('base-cli', [python, '-I', '-m', 'dsp_lab', '--help'])
            installed = Path(json.loads((OUT / 'resources-base-import.log').read_text())['module'])
            consumer = work / 'wheel-consumer'
            run('wheel-consumer-configure', [CMAKE, '-S', ROOT / 'examples', '-B', consumer,
                '-G', 'Unix Makefiles', '-DCMAKE_CXX_COMPILER=' + CXX,
                '-DCMAKE_CXX_FLAGS=-O2', '-DCMAKE_BUILD_TYPE=',
                '-DDSPLab_DIR=' + str(installed / 'cmake')])
            run('wheel-consumer-build', [CMAKE, '--build', consumer, '--parallel', '2', '--target',
                'cpp-neumaier-interleave', 'cpp-crossing-verification-scratch'])
            run('wheel-consumer-interleave', [consumer / 'cpp-neumaier-interleave'])
            run('wheel-consumer-crossing', [consumer / 'cpp-crossing-verification-scratch'])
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
