"""Source/package qualification for the optional Worker41 placement extension.

Fixed isolated source and read-only dependency tools. No consumer pin, device,
timing, defaults, network fetch or external implementation dependency changes.
"""
from pathlib import Path
import argparse
import hashlib
import importlib.metadata
import json
import os
import resource
import shutil
import subprocess
import sys
import tarfile
import zipfile

from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace

REPO = Path('/private/tmp/voxshift-worker41-dsp-lab')
OUT = REPO / 'docs/validation/worker41-placement'
PYTHON = Path('/private/tmp/voxshift-interleave30-published-env/bin/python')
CXX = Path('/private/tmp/dsp-lab-magnitude25-tools/c++')
CMAKE = Path('/private/tmp/voxshift-host38/git-consumer-env/bin/cmake')
CTEST = CMAKE.with_name('ctest')
BASE = 'a78841f89c93baeea496ae19b5ce8a5354c995ee'
HEADER = 'dsp_lab/runtime_thread_placement.hpp'
SOURCE_HEADERS = REPO / 'src/dsp_lab/include'


def identities():
    return {str(p.relative_to(SOURCE_HEADERS)): sha256(p) for p in sorted(SOURCE_HEADERS.rglob('*.hpp'))}


def old_headers_unchanged():
    paths = subprocess.check_output(['git', 'ls-tree', '-r', '--name-only', BASE, '--',
                                     'src/dsp_lab/include'], cwd=REPO, text=True).splitlines()
    assert len(paths) == 64
    for path in paths:
        original = subprocess.check_output(['git', 'show', BASE + ':' + path], cwd=REPO)
        assert (REPO / path).read_bytes() == original


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase', choices=['python', 'distribution', 'cmake'])
    args = parser.parse_args()
    output = OUT / (args.phase + '01')
    output.mkdir(exist_ok=False)
    old_headers_unchanged()
    headers = identities()
    assert len(headers) == 65
    record = dict(schema='dsp-lab-worker41-shared-qualification-v1', phase=args.phase,
        status='running', source_head=subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=REPO, text=True).strip(),
        recipe_sha256=sha256(__file__), headers=headers, all_old64_headers_unchanged=True,
        source_import_policy='PYTHONPATH selects this isolated source; existing interpreter dependencies are read-only. This is not a published Git-pin install claim.',
        steps=[], core_dump_soft_limit=0, CPU_timing_claim=False, ARM_execution_claim=False, device_action=False)
    resource.setrlimit(resource.RLIMIT_CORE, (0, resource.getrlimit(resource.RLIMIT_CORE)[1]))
    workspace = None
    generated = [REPO / name for name in ['build', 'dist', 'src/freqheads_dsp_lab.egg-info']]
    assert not any(path.exists() for path in generated), 'Do not overwrite preexisting generated files'

    def save():
        write_json(output / 'result.json', record)

    def run(name, argv, *, cwd=REPO, env, timeout=1800):
        row = dict(name=name, argv=list(map(str, argv)), cwd=str(cwd))
        record['steps'].append(row)
        save()
        try:
            with (output / (name + '.log')).open('wb') as stream:
                result = subprocess.run(row['argv'], cwd=cwd, env=env, stdout=stream,
                                        stderr=subprocess.STDOUT, timeout=timeout)
            row['returncode'] = result.returncode
            result.check_returncode()
        except BaseException as error:
            row['error'] = repr(error)
            raise
        finally:
            row['log_sha256'] = sha256(output / (name + '.log'))
            save()
        return (output / (name + '.log')).read_text()

    try:
        with audio_workspace() as workspace:
            env = dict(os.environ, PYTHONPATH=str(REPO / 'src'), PYTHONDONTWRITEBYTECODE='1',
                PIP_NO_INDEX='1', PIP_DISABLE_PIP_VERSION_CHECK='1', PIP_CACHE_DIR=str(workspace / 'pip-cache'),
                TMPDIR=str(workspace), CXX=str(CXX), CXXFLAGS='', CMAKE=str(CMAKE),
                PATH=str(CMAKE.parent) + os.pathsep + str(CXX.parent) + os.pathsep + os.environ['PATH'])
            clean = dict(env)
            clean.pop('PYTHONPATH', None)
            provenance = run('source-binding', [PYTHON, '-B', '-c',
                'import json,sys,dsp_lab;from dsp_lab.cpp import get_include;from dsp_lab.provenance import toolchain;'
                'print(json.dumps({"python":sys.executable,"module":dsp_lab.__file__,"include":str(get_include()),"metadata":toolchain()}))'], env=env)
            binding = json.loads(provenance)
            assert Path(binding['module']) == REPO / 'src/dsp_lab/__init__.py'
            assert Path(binding['include']) == SOURCE_HEADERS
            record['source_binding'] = binding
            if args.phase == 'python':
                run('full-unittest', [PYTHON, '-B', '-m', 'unittest', 'discover', '-s', 'tests', '-v'], env=env)
                run('api-drift', [PYTHON, '-B', 'tools/build_api_docs.py', '--output', 'docs', '--check'], env=env)
            elif args.phase == 'distribution':
                run('build-wheel-sdist', [PYTHON, '-B', '-m', 'build', '--no-isolation', '--outdir', workspace / 'dist'], env=env)
                wheel, = (workspace / 'dist').glob('*.whl')
                sdist, = (workspace / 'dist').glob('*.tar.gz')
                with zipfile.ZipFile(wheel) as archive:
                    for name, digest in headers.items():
                        assert hashlib.sha256(archive.read('dsp_lab/include/' + name)).hexdigest() == digest
                with tarfile.open(sdist) as archive:
                    names = archive.getnames()
                    prefix = names[0].split('/')[0]
                    for name, digest in headers.items():
                        assert hashlib.sha256(archive.extractfile(prefix + '/src/dsp_lab/include/' + name).read()).hexdigest() == digest
                    assert prefix + '/docs/api/thread-placement.md' in names
                    assert prefix + '/tests/cpp/runtime_thread_placement_test.cpp' in names
                record['distribution'] = dict(wheel=dict(bytes=wheel.stat().st_size, sha256=sha256(wheel)),
                    sdist=dict(bytes=sdist.stat().st_size, sha256=sha256(sdist)), all65_headers_exact=True)
                run('install-wheel-target', [PYTHON, '-B', '-m', 'pip', 'install', '--no-index', '--no-deps',
                    '--no-compile', '--ignore-installed', '--target', workspace / 'site', wheel], cwd=workspace, env=clean)
                target = workspace / 'site'
                locations = run('wheel-base-import', [PYTHON, '-I', '-S', '-B', '-c',
                    'import sys;sys.path.insert(0,' + repr(str(target)) + ');import json,dsp_lab;'
                    'from dsp_lab.cpp import get_include,cmake_dir;'
                    'print(json.dumps({"module":dsp_lab.__file__,"include":str(get_include()),"cmake":str(cmake_dir())}))'],
                    cwd=workspace, env=clean)
                installed = json.loads(locations)
                assert Path(installed['module']).is_relative_to(target)
                installed_headers = Path(installed['include'])
                assert {str(p.relative_to(installed_headers)): sha256(p) for p in installed_headers.rglob('*.hpp')} == headers
                record['fresh_wheel_only_locations'] = installed
                consumer = workspace / 'consumer'
                consumer.mkdir()
                shutil.copyfile(REPO / 'tests/cpp/runtime_thread_placement_test.cpp', consumer / 'contract.cpp')
                guide = (REPO / 'docs/api/thread-placement.md').read_text()
                (consumer / 'example.cpp').write_text(guide.split('```cpp\n', 1)[1].split('```', 1)[0])
                (consumer / 'CMakeLists.txt').write_text('''cmake_minimum_required(VERSION 3.16)
project(PlacementWheelConsumer LANGUAGES CXX)
find_package(DSPLab CONFIG REQUIRED)
find_package(Threads REQUIRED)
enable_testing()
foreach(name IN ITEMS contract example)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE DSPLab::runtime Threads::Threads)
  add_test(NAME ${name} COMMAND ${name})
endforeach()
''')
                run('wheel-consumer-configure', [CMAKE, '-S', consumer, '-B', workspace / 'build',
                    '-DDSPLab_DIR=' + installed['cmake'], '-DCMAKE_CXX_COMPILER=' + str(CXX),
                    '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'], cwd=workspace, env=clean)
                run('wheel-consumer-build', [CMAKE, '--build', workspace / 'build', '--parallel', '2'], cwd=workspace, env=clean)
                run('wheel-consumer-tests', [CTEST, '--test-dir', workspace / 'build', '--output-on-failure'], cwd=workspace, env=clean)
                commands = json.loads((workspace / 'build/compile_commands.json').read_text())
                assert all(str(installed_headers) in c['command'] and str(SOURCE_HEADERS) not in c['command'] for c in commands)
                write_json(output / 'wheel-consumer-compile-commands.json', commands)
                record['wheel_only_include_routing_verified'] = True
            else:
                build = workspace / 'build'
                run('source-cmake-configure', [CMAKE, '-S', REPO, '-B', build,
                    '-DDSP_LAB_BUILD_TESTS=ON', '-DDSP_LAB_BUILD_EXAMPLES=ON',
                    '-DCMAKE_CXX_COMPILER=' + str(CXX), '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON'], env=env)
                run('source-cmake-full-build', [CMAKE, '--build', build, '--parallel', '2'], env=env)
                run('source-cmake-full-tests', [CTEST, '--test-dir', build, '--output-on-failure'], env=env)
                prefix = workspace / 'install'
                run('source-cmake-install', [CMAKE, '--install', build, '--prefix', prefix], env=env)
                assert {str(p.relative_to(prefix / 'include')): sha256(p) for p in (prefix / 'include').rglob('*.hpp')} == headers
                commands = json.loads((build / 'compile_commands.json').read_text())
                affected = [c for c in commands if c['file'].endswith('runtime_thread_placement_test.cpp')]
                assert len(affected) == 1 and str(SOURCE_HEADERS) in affected[0]['command']
                write_json(output / 'placement-compile-command.json', affected)
                record['CMake_installed65_headers_exact'] = True
            assert identities() == headers
            old_headers_unchanged()
            record['status'] = 'passed'
    except BaseException as error:
        record.update(status='failure_retained', error=repr(error))
        raise
    finally:
        for path in generated:
            if path.is_dir():
                shutil.rmtree(path)
        record.update(owned_workspace_removed=workspace is not None and not workspace.exists(),
                      owned_generated_build_metadata_removed=not any(path.exists() for path in generated),
                      all65_header_bytes_unchanged_during_checks=identities() == headers)
        save()
    print(json.dumps(dict(phase=args.phase, status=record['status'],
                         workspace_removed=record['owned_workspace_removed'])))


if __name__ == '__main__':
    main()
