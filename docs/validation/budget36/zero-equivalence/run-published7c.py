"""Correctness-only published7c/frozen-header comparison in a disposable workspace."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import platform
import subprocess
import sys
import time

from dsp_lab.cpp import get_include
from dsp_lab.provenance import toolchain
from dsp_lab.workspace import audio_workspace

HERE = Path(__file__).resolve().parent
PIN = '7c0f17a3e4654168d47b8e6eefb9916699415b96'


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def ident(path):
    path = Path(path)
    return {'path': str(path), 'sha256': sha(path), 'bytes': path.stat().st_size}


def inventory(path):
    return {str(p.relative_to(path)): sha(p) for p in sorted(path.rglob('*')) if p.is_file()}


def main(args):
    record_path = HERE / 'published7c-check.json'
    assert not record_path.exists()
    source = HERE / 'zero-equivalence36-portable.cpp'
    include = args.include.resolve(strict=True)
    frozen = args.frozen_header.resolve(strict=True)
    compiler = args.compiler.resolve(strict=True)
    assert platform.machine() in ('arm64', 'aarch64'), 'Both original FZ scopes require actual AArch64 execution'
    assert sys.flags.isolated and sys.dont_write_bytecode
    assert toolchain() == {'package': 'freqheads-dsp-lab', 'version': '1.2.0.dev36', 'source_commit': PIN}
    assert get_include().resolve() == include
    assert sha(frozen) == 'bcb803d48c1f6dbbda94a5b1de41e0a01e7dfad6a951898b67cac436deee03b3'
    assert sha(include / 'dsp_lab/runtime_blocked_yin.hpp') == '93d49aaf828814023476cae04ea6b5a4b13135bfaa856d3fbd25f1f9ba912645'
    baseline_pitch = frozen.parent / 'runtime_pitch.hpp'
    assert sha(baseline_pitch) == sha(include / 'dsp_lab/runtime_pitch.hpp')
    inputs = [ident(p) for p in (source, frozen, baseline_pitch, compiler)]
    headers_before = inventory(include)
    version = subprocess.run([str(compiler), '--version'], capture_output=True, text=True, timeout=15)
    assert version.returncode == 0
    sdk = subprocess.run(['/usr/bin/xcrun', '--show-sdk-path'], capture_output=True, text=True, timeout=15)
    assert sdk.returncode == 0
    report = {'schema': 'dsp-lab-budget36-published7c-cross-version-correctness-v1',
              'created_unix': time.time(), 'status': 'running_correctness_only',
              'objective': 'Preserve the exact final public-result/curve comparator and compare actual published7c default sample-cadence block against the explicitly supplied frozen old implementation header.',
              'source': ident(source), 'portable_diff': ident(HERE / 'portable-source.diff'),
              'runner': ident(__file__), 'python': sys.executable, 'toolchain': toolchain(),
              'compiler': ident(compiler), 'compiler_version_argv': version.args,
              'compiler_version_returncode': version.returncode, 'compiler_version_stdout': version.stdout,
              'compiler_version_stderr': version.stderr, 'sdk_path_argv': sdk.args, 'sdk_path': sdk.stdout.strip(),
              'headers': {'published_blocked': ident(include / 'dsp_lab/runtime_blocked_yin.hpp'),
                          'frozen_old_blocked': ident(frozen), 'common_published_runtime_pitch': ident(include / 'dsp_lab/runtime_pitch.hpp'),
                          'baseline_runtime_pitch': ident(baseline_pitch), 'published_all_header_sha256': headers_before},
              'declared_cohort': {'rates': [8000, 44100, 48000, 96000, 192000], 'phases': list(range(8)),
                                  'FZ_scopes': [0, 1], 'rounding': 'FE_TONEAREST; source restores original FP environment',
                                  'window': 'ceil(rate/65/32)*32', 'estimate_cadence': 29,
                                  'policy': 'default sampleCadence only; optional aligned/nominal cadence is not an equality target',
                                  'inputs_and_comparators': 'Unchanged final v2 source: active/quiet/re-entry phases, tiny nonzero and signed zero, reset; all nine public result fields plus queried difference/normalized-difference curves. Double bytes exact except paired NaNs accepted by original comparator.'},
              'not_performed': ['speed measurement', 'audio rendering', 'plugin integration', 'device execution', 'optional cadence equality qualification'],
              'historical_scope': 'Retained historical records concern pre-publication body9dd. Optional nominal cadence was added later; this fresh run closes the default-policy published7c cross-version gap without rewriting history.'}
    scratch_path = None
    try:
        with audio_workspace() as scratch:
            scratch_path = scratch
            binary = scratch / 'zero-equivalence36-published7c'
            dependency = scratch / 'probe.d'
            command = [str(compiler), '-std=c++17', '-O2', '-I' + str(include),
                       '-DDSP_LAB_FROZEN_BLOCKED_YIN_HEADER="' + str(frozen) + '"',
                       '-MD', '-MF', str(dependency), str(source), '-o', str(binary)]
            env = dict(os.environ)
            env.update({name: str(scratch) for name in ('TMPDIR', 'TMP', 'TEMP', 'TEST_AUDIO_DIR')})
            env.update(CLANG_MODULE_CACHE_PATH=str(scratch / 'clang-module-cache'), CCACHE_DIR=str(scratch / 'ccache'))
            compile_result = subprocess.run(command, cwd=scratch, env=env, capture_output=True, text=True, timeout=120)
            for label, content in (('compile.stdout', compile_result.stdout), ('compile.stderr', compile_result.stderr)):
                (HERE / ('published7c-' + label)).write_text(content)
            report['compile'] = {'argv': command, 'actual_completed_process_args': list(compile_result.args),
                                 'returncode': compile_result.returncode, 'production_semantics': '-O2 with compiler-default contraction; no fast-math, precision or denormal flag changes',
                                 'stdout': ident(HERE / 'published7c-compile.stdout'), 'stderr': ident(HERE / 'published7c-compile.stderr')}
            assert compile_result.returncode == 0
            report['compiled_binary_before_cleanup'] = ident(binary)
            architecture = subprocess.run(['/usr/bin/file', str(binary)], capture_output=True, text=True, timeout=15)
            report['architecture'] = {'argv': architecture.args, 'returncode': architecture.returncode, 'stdout': architecture.stdout, 'stderr': architecture.stderr}
            assert architecture.returncode == 0 and 'arm64' in architecture.stdout
            deptext = dependency.read_text()
            (HERE / 'published7c-probe.dependencies.d').write_text(deptext)
            report['dependencies'] = ident(HERE / 'published7c-probe.dependencies.d')
            assert str(frozen) in deptext and str(include / 'dsp_lab/runtime_blocked_yin.hpp') in deptext
            run = subprocess.run([str(binary)], cwd=scratch, env=env, capture_output=True, text=True, timeout=180)
            (HERE / 'published7c-result.stdout.json').write_text(run.stdout)
            (HERE / 'published7c-result.stderr').write_text(run.stderr)
            report['execution'] = {'argv': list(run.args), 'returncode': run.returncode,
                                   'stdout': ident(HERE / 'published7c-result.stdout.json'), 'stderr': ident(HERE / 'published7c-result.stderr')}
            assert run.returncode == 0
            result = json.loads(run.stdout)
            report['result'] = result
            assert result['schema'] == 'blocked-zero36-frozen-equivalence-v2' and result['failures'] == 0
            assert result['checks'] == 1751502632
            assert all(result[key] == 255 for key in ('onset_phase_mask', 'quiet_phase_mask', 'late_quiet_phase_mask', 'reentry_phase_mask'))
            assert inputs == [ident(item['path']) for item in inputs] and inventory(include) == headers_before
            report.update(status='passed_actual_published7c_default_public_fields_and_curves', pass_=True,
                          all_declared_inputs_unchanged=True, published_headers_unchanged=True,
                          actual_FZ_scopes_executed=2, actual_AArch64_native_execution=True)
    except BaseException as error:
        report.update(status='failed_retained_no_threshold_change', pass_=False, error=repr(error))
        raise
    finally:
        report['temporary_workspace'] = str(scratch_path) if scratch_path else None
        report['temporary_binary_and_cache_removed'] = scratch_path is not None and not scratch_path.exists()
        report['cleanup_scope'] = 'Only new owned binary/dependency/compiler-cache workspace; all original/historical raw evidence retained.'
        report['pass'] = report.pop('pass_', False)
        record_path.write_text(json.dumps(report, indent=2) + '\n')
    assert report['temporary_binary_and_cache_removed']
    print(json.dumps({'report': ident(record_path), 'result': report['result'], 'pass': report['pass'],
                      'temporary_binary_and_cache_removed': report['temporary_binary_and_cache_removed']}))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--include', type=Path, required=True)
    parser.add_argument('--frozen-header', type=Path, required=True)
    parser.add_argument('--compiler', type=Path, required=True)
    main(parser.parse_args())
