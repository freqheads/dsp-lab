"""Fixed native CMake build/CTest/install qualification; no timing evidence."""
import json
import os
from pathlib import Path
import sys
import time

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation/shared31-cmake01'
CMAKE = '/private/tmp/fatstack-memory-tools-venv/lib/python3.13/site-packages/cmake/data/bin/cmake'
CTEST = str(Path(CMAKE).with_name('ctest'))
CXX = '/private/tmp/dsp-lab-magnitude25-tools/c++'


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def main():
    OUT.mkdir(exist_ok=False)
    env = dict(os.environ, CXX=CXX, CXXFLAGS='', PYTHONDONTWRITEBYTECODE='1')
    scope = {'schema': 'shared31-cmake01-scope-v1', 'timed': False,
             'compiler': ident(CXX), 'cmake': ident(CMAKE), 'ctest': ident(CTEST),
             'outer_workspace': None, 'outer_workspace_removed': False,
             'source_headers': {}, 'installed_headers': {}, 'stages': []}
    work = None

    def run(name, command):
        command = [str(arg) for arg in command]
        path = OUT / (name + '-process.json')
        log = OUT / (name + '.log')
        row = {'schema': 'shared31-cmake01-process-v1', 'stage': name, 'argv': command,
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
            raise ValueError('Actual CMake qualification argv changed')
        if row['returncode'] != 0:
            raise RuntimeError(name + ' failed with actual return code ' + str(row['returncode']))
        print(name, flush=True)

    try:
        with audio_workspace() as work:
            scope['outer_workspace'] = str(work)
            build, install, consumer = work / 'build', work / 'install', work / 'consumer'
            run('version', [CMAKE, '--version'])
            run('configure', [CMAKE, '-S', ROOT, '-B', build, '-G', 'Unix Makefiles',
                '-DCMAKE_CXX_COMPILER=' + CXX, '-DCMAKE_CXX_FLAGS=-O2',
                '-DCMAKE_BUILD_TYPE=', '-DDSP_LAB_BUILD_EXAMPLES=ON',
                '-DDSP_LAB_BUILD_TESTS=ON', '-DCMAKE_INSTALL_PREFIX=' + str(install)])
            run('build', [CMAKE, '--build', build, '--parallel', '2'])
            run('ctest', [CTEST, '--test-dir', build, '--output-on-failure', '--parallel', '1'])
            run('install', [CMAKE, '--install', build])
            sources = sorted((ROOT / 'src/dsp_lab/include/dsp_lab').glob('*.hpp'))
            installed = sorted((install / 'include/dsp_lab').glob('*.hpp'))
            scope['source_headers'] = {path.name: sha256(path) for path in sources}
            scope['installed_headers'] = {path.name: sha256(path) for path in installed}
            if len(sources) != 59 or scope['source_headers'] != scope['installed_headers']:
                raise AssertionError('Native CMake install changed or omitted header resources')
            run('consumer-configure', [CMAKE, '-S', ROOT / 'examples', '-B', consumer,
                '-G', 'Unix Makefiles', '-DCMAKE_CXX_COMPILER=' + CXX,
                '-DCMAKE_CXX_FLAGS=-O2', '-DCMAKE_BUILD_TYPE=',
                '-DCMAKE_PREFIX_PATH=' + str(install)])
            run('consumer-build', [CMAKE, '--build', consumer, '--parallel', '2', '--target',
                'cpp-neumaier-interleave', 'cpp-crossing-verification-scratch'])
            run('consumer-interleave', [consumer / 'cpp-neumaier-interleave'])
            run('consumer-crossing', [consumer / 'cpp-crossing-verification-scratch'])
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
