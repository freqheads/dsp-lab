"""Named first full shared-suite check; no timing or product admission."""
from pathlib import Path
import hashlib
import json
import os
import subprocess
import sys
from dsp_lab.provenance import toolchain
from dsp_lab.workspace import run_case

ROOT = Path('/private/tmp/dsp-lab-blocked-yin33-integration')
OUT = Path('/private/tmp/dsp-lab-blocked-yin33-validation/full-python')


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    OUT.mkdir(exist_ok=False)
    listed = subprocess.run(
        ['git', 'ls-files', '--cached', '--others', '--exclude-standard', '-z'],
        cwd=ROOT, capture_output=True, check=True).stdout.split(b'\0')
    files = sorted({p.decode() for p in listed if p})
    before = {p: digest(ROOT / p) for p in files if (ROOT / p).is_file()}
    environment = dict(os.environ, CXX='/private/tmp/dsp-lab-magnitude25-tools/c++',
                       CXXFLAGS='', PYTHONDONTWRITEBYTECODE='1')
    environment['PATH'] = ('/private/tmp/dsp-lab-magnitude25-tools:'
        '/private/tmp/dsp-lab-blocked-yin33-env/bin:' + environment['PATH'])
    command = [sys.executable, '-B', '-m', 'unittest', 'discover',
               '-s', str(ROOT / 'tests'), '-v']
    report = {'schema': 'dsp-lab-blocked32-full-python-v1', 'status': 'running',
              'source_mode': 'Explicit unpublished editable source',
              'package': toolchain(), 'argv': command, 'source_hashes': before,
              'compiler_wrapper_sha256': digest(environment['CXX']),
              'launcher_sha256': digest(__file__)}
    (OUT / 'receipt.json').write_text(json.dumps(report, indent=2) + '\n')
    try:
        with (OUT / 'suite.log').open('w') as stream:
            completed = run_case(command, env=environment, stdout=stream,
                                 stderr=stream, timeout=1200)
        report.update(actual_args=completed.args, actual_exit=completed.returncode,
                      shared_outer_workspace_closed=True)
        report['source_hashes_unchanged'] = all(
            digest(ROOT / name) == value for name, value in before.items())
        report['status'] = ('passed' if completed.returncode == 0 and
                            report['source_hashes_unchanged'] else 'failed-retained')
    except BaseException as error:
        report.update(status='failed-retained', error=repr(error))
        raise
    finally:
        if (OUT / 'suite.log').exists():
            report['log_sha256'] = digest(OUT / 'suite.log')
        (OUT / 'receipt.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({key: report[key] for key in
                     ('status', 'actual_exit', 'source_hashes_unchanged')}))
    print((OUT / 'suite.log').read_text()[-6000:])
    if report['status'] != 'passed':
        raise SystemExit(1)


if __name__ == '__main__':
    main()
