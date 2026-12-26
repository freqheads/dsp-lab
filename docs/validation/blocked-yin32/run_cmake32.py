"""Named first CMake build/CTest/install checks for the optional header."""
from pathlib import Path
import hashlib
import json
import os
import sys
from dsp_lab.workspace import run_case

ROOT = Path('/private/tmp/dsp-lab-blocked-yin33-integration')
OUT = Path('/private/tmp/dsp-lab-blocked-yin33-validation/cmake')
BUILD = Path('/private/tmp/dsp-lab-blocked-yin33-cmake-build')
INSTALL = Path('/private/tmp/dsp-lab-blocked-yin33-cmake-install')
CMAKE_BIN = Path('/private/tmp/fatstack-memory-tools-venv/lib/python3.13/site-packages/cmake/data/bin')


def main():
    OUT.mkdir(exist_ok=False)
    if BUILD.exists() or INSTALL.exists():
        raise RuntimeError('Fresh CMake build/install paths required')
    env = dict(os.environ, CXX='/private/tmp/dsp-lab-magnitude25-tools/c++',
               CXXFLAGS='', PYTHONDONTWRITEBYTECODE='1')
    env['PATH'] = (str(CMAKE_BIN) + ':/private/tmp/dsp-lab-magnitude25-tools:'
                  '/private/tmp/dsp-lab-blocked-yin33-env/bin:' + env['PATH'])
    stages = [
        ('configure', [str(CMAKE_BIN / 'cmake'), '-S', str(ROOT), '-B', str(BUILD),
                       '-DDSP_LAB_BUILD_TESTS=ON', '-DDSP_LAB_BUILD_EXAMPLES=ON',
                       '-DCMAKE_BUILD_TYPE=Release', '-DCMAKE_EXPORT_COMPILE_COMMANDS=ON',
                       '-DCMAKE_CXX_COMPILER=' + env['CXX']]),
        ('build', [str(CMAKE_BIN / 'cmake'), '--build', str(BUILD), '--parallel', '2']),
        ('ctest', [str(CMAKE_BIN / 'ctest'), '--test-dir', str(BUILD), '--output-on-failure', '-V']),
        ('example', [str(BUILD / 'dsp-lab-blocked-yin-example')]),
        ('install', [str(CMAKE_BIN / 'cmake'), '--install', str(BUILD), '--prefix', str(INSTALL)]),
    ]
    report = {'schema': 'dsp-lab-blocked32-cmake-first-check-v1',
              'status': 'running', 'timed': False, 'stages': [],
              'build': str(BUILD), 'install': str(INSTALL)}
    try:
        for name, command in stages:
            with (OUT / (name + '.log')).open('w') as stream:
                actual = run_case(command, env=env, stdout=stream, stderr=stream, timeout=1200)
            row = {'stage': name, 'argv': command, 'actual_args': actual.args,
                   'actual_exit': actual.returncode, 'shared_process_workspace_closed': True,
                   'log_sha256': hashlib.sha256((OUT / (name + '.log')).read_bytes()).hexdigest()}
            report['stages'].append(row)
            (OUT / 'receipt.json').write_text(json.dumps(report, indent=2) + '\n')
            if actual.returncode != 0:
                raise RuntimeError(name + ' failed; retain first attempt')
        headers = {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
                   for p in (INSTALL / 'include/dsp_lab').glob('*.hpp')}
        if len(headers) != 60:
            raise RuntimeError('Installed header inventory differs')
        report.update(status='passed', installed_headers60=headers)
    except BaseException as error:
        report.update(status='failed-retained', error=repr(error))
        raise
    finally:
        (OUT / 'receipt.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({'status': report['status'], 'stages': len(report['stages'])}))
    print((OUT / 'ctest.log').read_text()[-6000:])


if __name__ == '__main__':
    main()
