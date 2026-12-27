"""Shared/package qualification of the explicit heap-staged setup APIs.

Consumer source/pins, SDK worker probes, devices and performance are excluded.
The existing dependency interpreter is read-only; source binding is explicit.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import resource
import shutil
import subprocess
import tarfile
import zipfile

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT/'docs/validation/worker41-setup-stack'
PYTHON = Path('/private/tmp/voxshift-interleave30-published-env/bin/python')
CXX = Path('/private/tmp/dsp-lab-magnitude25-tools/c++')
CMAKE = Path('/private/tmp/voxshift-host38/git-consumer-env/bin/cmake')
CTEST = CMAKE.with_name('ctest')
BASE = 'a78841f89c93baeea496ae19b5ce8a5354c995ee'
INCLUDE = ROOT/'src/dsp_lab/include'
CHANGED = {'runtime_resampling.hpp', 'runtime_resampling_float.hpp',
           'runtime_cached_chebyshev_history.hpp', 'runtime_cached_power9_history.hpp'}


def headers():
    return {str(p.relative_to(INCLUDE)): sha256(p) for p in sorted(INCLUDE.rglob('*.hpp'))}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase', choices=['python', 'distribution', 'cmake'])
    args = parser.parse_args()
    output = OUT/(args.phase+'01')
    output.mkdir(exist_ok=False)
    resource.setrlimit(resource.RLIMIT_CORE, (0, resource.getrlimit(resource.RLIMIT_CORE)[1]))
    inventory = headers()
    original_names = subprocess.check_output(['git', '-C', str(ROOT), 'ls-tree', '-r', '--name-only', BASE,
        '--', 'src/dsp_lab/include'], text=True).splitlines()
    assert len(original_names) == len(inventory) == 64
    changed = []
    for name in original_names:
        original = subprocess.check_output(['git', '-C', str(ROOT), 'show', BASE+':'+name])
        if (ROOT/name).read_bytes() != original:
            changed.append(Path(name).name)
    assert set(changed) == CHANGED
    record = dict(schema='dsp-lab-heap-setup-shared-qualification-v1', phase=args.phase,
        status='running', source_head=subprocess.check_output(['git', '-C', str(ROOT), 'rev-parse', 'HEAD'], text=True).strip(),
        base=BASE, headers=inventory, changed_runtime_headers=changed,
        recipe_sha256=sha256(__file__), steps=[], core_dump_soft_limit=0,
        scope='Shared source/package qualification only; no SDK worker rerun, consumer change, performance, device or release',
        source_import_policy='Explicit isolated-source PYTHONPATH with read-only historical interpreter dependencies; not a Git-pin installation claim')
    generated = [ROOT/name for name in ['build', 'dist', 'src/freqheads_dsp_lab.egg-info']]
    assert not any(p.exists() for p in generated)
    workspace = None

    def save():
        write_json(output/'result.json', record)

    def run(label, command, env, cwd=ROOT, timeout=1800):
        row = dict(label=label, argv=list(map(str, command)), cwd=str(cwd))
        record['steps'].append(row)
        save()
        try:
            with (output/(label+'.log')).open('wb') as stream:
                result = subprocess.run(row['argv'], cwd=cwd, env=env, stdout=stream,
                                        stderr=subprocess.STDOUT, timeout=timeout)
            row['returncode'] = result.returncode
            result.check_returncode()
        except BaseException as error:
            row['error'] = repr(error)
            raise
        finally:
            row['log_sha256'] = sha256(output/(label+'.log'))
            save()
        return (output/(label+'.log')).read_text()

    try:
        with audio_workspace() as workspace:
            env = dict(os.environ, PYTHONPATH=str(ROOT/'src'), PYTHONDONTWRITEBYTECODE='1',
                CXX=str(CXX), CXXFLAGS='', CMAKE=str(CMAKE), TMPDIR=str(workspace),
                PIP_NO_INDEX='1', PIP_DISABLE_PIP_VERSION_CHECK='1', PIP_CACHE_DIR=str(workspace/'pip-cache'),
                PATH=str(CMAKE.parent)+os.pathsep+str(CXX.parent)+os.pathsep+os.environ['PATH'])
            env.pop('DSP_LAB_SETUP_STACK_EVIDENCE', None)
            clean = dict(env)
            clean.pop('PYTHONPATH', None)
            binding = json.loads(run('source-binding', [PYTHON, '-B', '-c',
                'import json,dsp_lab;from dsp_lab.cpp import get_include;print(json.dumps(dict(module=dsp_lab.__file__,include=str(get_include()))))'], env))
            assert Path(binding['module']) == ROOT/'src/dsp_lab/__init__.py'
            assert Path(binding['include']) == INCLUDE
            record['actual_source_binding'] = binding
            if args.phase == 'python':
                run('full-unittest', [PYTHON, '-B', '-m', 'unittest', 'discover', '-s', 'tests', '-v'], env)
                run('api-drift', [PYTHON, '-B', 'tools/build_api_docs.py', '--output', 'docs', '--check'], env)
            elif args.phase == 'distribution':
                run('wheel-sdist-build', [PYTHON, '-B', '-m', 'build', '--no-isolation', '--outdir', workspace/'dist'], env)
                wheel, = (workspace/'dist').glob('*.whl')
                sdist, = (workspace/'dist').glob('*.tar.gz')
                with zipfile.ZipFile(wheel) as archive:
                    assert {name: hashlib.sha256(archive.read('dsp_lab/include/'+name)).hexdigest() for name in inventory} == inventory
                with tarfile.open(sdist) as archive:
                    names = archive.getnames()
                    prefix = names[0].split('/')[0]
                    assert {name: hashlib.sha256(archive.extractfile(prefix+'/src/dsp_lab/include/'+name).read()).hexdigest() for name in inventory} == inventory
                    for name in ['docs/api/heap-staged-setup.md', 'examples/cpp_heap_staged_setup.cpp',
                                 'tests/cpp/runtime_heap_staged_setup_contract_test.cpp']:
                        assert prefix+'/'+name in names
                record['distribution'] = dict(wheel_sha256=sha256(wheel), wheel_bytes=wheel.stat().st_size,
                    sdist_sha256=sha256(sdist), sdist_bytes=sdist.stat().st_size, all64_headers_exact=True)
                target = workspace/'site'
                run('wheel-install-target', [PYTHON, '-B', '-m', 'pip', 'install', '--no-index', '--no-deps', '--no-compile',
                    '--ignore-installed', '--target', target, wheel], clean, cwd=workspace)
                installed = json.loads(run('wheel-only-import', [PYTHON, '-I', '-S', '-B', '-c',
                    'import sys;sys.path.insert(0,'+repr(str(target))+');import json,dsp_lab;from dsp_lab.cpp import get_include,cmake_dir;'
                    'print(json.dumps(dict(module=dsp_lab.__file__,include=str(get_include()),cmake=str(cmake_dir()))))'], clean, cwd=workspace))
                assert Path(installed['module']).is_relative_to(target)
                wheel_include = Path(installed['include'])
                assert {str(p.relative_to(wheel_include)): sha256(p) for p in wheel_include.rglob('*.hpp')} == inventory
                consumer = workspace/'consumer'
                consumer.mkdir()
                shutil.copyfile(ROOT/'examples/cpp_heap_staged_setup.cpp', consumer/'example.cpp')
                shutil.copyfile(ROOT/'tests/cpp/runtime_heap_staged_setup_contract_test.cpp', consumer/'contract.cpp')
                shutil.copyfile(ROOT/'tests/cpp/allocation_test_attributes.hpp', consumer/'allocation_test_attributes.hpp')
                (consumer/'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.16)
project(HeapSetupWheelConsumer LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
find_package(Threads REQUIRED)
enable_testing()
foreach(name IN ITEMS example contract)
 add_executable(${name} ${name}.cpp)
 target_link_libraries(${name} PRIVATE DSPLab::runtime Threads::Threads)
 target_compile_definitions(${name} PRIVATE _GNU_SOURCE=1)
 target_compile_options(${name} PRIVATE -O2 -fno-fast-math)
 add_test(NAME ${name} COMMAND ${name})
endforeach()
add_test(NAME small-setup COMMAND contract --small-stack)
''')
                run('wheel-consumer-configure', [CMAKE, '-S', consumer, '-B', workspace/'build',
                    '-DDSPLab_DIR='+installed['cmake'], '-DCMAKE_CXX_COMPILER='+str(CXX), '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'], clean, cwd=workspace)
                run('wheel-consumer-build', [CMAKE, '--build', workspace/'build', '--parallel', '2'], clean, cwd=workspace)
                run('wheel-consumer-tests', [CTEST, '--test-dir', workspace/'build', '--output-on-failure'], clean, cwd=workspace)
                commands = json.loads((workspace/'build/compile_commands.json').read_text())
                assert all(str(wheel_include) in row['command'] and str(INCLUDE) not in row['command'] for row in commands)
                write_json(output/'wheel-compile-commands.json', commands)
                record.update(wheel_only_binding=installed, wheel_only_routing_verified=True)
            else:
                build = workspace/'build'
                run('cmake-configure', [CMAKE, '-S', ROOT, '-B', build, '-DDSP_LAB_BUILD_TESTS=ON',
                    '-DDSP_LAB_BUILD_EXAMPLES=ON', '-DCMAKE_CXX_COMPILER='+str(CXX), '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'], env)
                run('cmake-build', [CMAKE, '--build', build, '--parallel', '2'], env)
                run('cmake-tests', [CTEST, '--test-dir', build, '--output-on-failure'], env)
                run('setup-example', [build/'dsp-lab-heap-staged-setup-example'], env)
                prefix = workspace/'install'
                run('cmake-install', [CMAKE, '--install', build, '--prefix', prefix], env)
                assert {str(p.relative_to(prefix/'include')): sha256(p) for p in (prefix/'include').rglob('*.hpp')} == inventory
                commands = json.loads((build/'compile_commands.json').read_text())
                selected = [row for row in commands if 'runtime_heap_staged_setup_contract_test.cpp' in row['file']]
                assert len(selected) == 2 and all(str(INCLUDE) in row['command'] for row in selected)
                write_json(output/'setup-compile-commands.json', selected)
                record['cmake_installed64_headers_exact'] = True
            assert headers() == inventory
            record['status'] = 'passed'
    except BaseException as error:
        record.update(status='failure_retained', error=repr(error))
        raise
    finally:
        for path in generated:
            if path.is_dir():
                shutil.rmtree(path)
        record.update(owned_workspace_removed=workspace is not None and not workspace.exists(),
            owned_generated_metadata_removed=not any(p.exists() for p in generated), all64_headers_unchanged=headers() == inventory)
        save()
    print(json.dumps(dict(phase=args.phase, status=record['status'], workspace_removed=record['owned_workspace_removed'])))


if __name__ == '__main__':
    main()
