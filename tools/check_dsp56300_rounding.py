#!/usr/bin/env python3
"""Check manual-defined rounding V/L while retaining conflicting original behavior."""
import argparse
import os
import shlex
import subprocess
from pathlib import Path
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True,
                        help='Upstream DSP56300 source directory containing dsp56kEmu and asmjit')
    parser.add_argument('--build', type=Path, required=True,
                        help='Build directory containing dsp56kEmu/dsp56kBase/asmjit libraries')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--ubsan', action='store_true')
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Use a fresh output receipt')
    root = Path(__file__).resolve().parents[1]
    sources = [root / 'tests/cpp/dsp56300_rounding_reference.cpp',root/'src/dsp_lab/include/dsp_lab/runtime_accumulator_rounding.hpp',root/'src/dsp_lab/include/dsp_lab/runtime_accumulator_flags.hpp',Path(__file__)]
    libraries = [args.build / part for part in (
        'dsp56kEmu/libdsp56kEmu.a', 'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
    before = {str(p.relative_to(root)): sha256(p) for p in sources}
    original_files=sorted(p for p in args.source.rglob('*') if p.is_file())
    original_before={str(p.relative_to(args.source)):sha256(p) for p in original_files}
    cache=args.build.parent/'CMakeCache.txt';ninja=args.build.parent/'build.ninja'
    if '-DDSP56K_FORCE_INTERPRETER' not in cache.read_text() or '-DDSP56300_DEBUGGER=0' not in ninja.read_text():raise ValueError('Use a matching FORCE_INTERPRETER DEBUGGER0 build')
    report = dict(scope='Manual-defined RND V/L correction; independent raw56 data and actual fullSR. Original-interpreter historical comparator remains strict; required positive-overflow V/L disputes counted separately. No physical hardware or plugin claim',
                  source_sha256=before, libraries_sha256={str(p): sha256(p) for p in libraries},
                  runs=[], ubsan=args.ubsan,
                  reference_sources_sha256=original_before, original_build_config_sha256={str(cache):sha256(cache),str(ninja):sha256(ninja)})
    scratch = None
    try:
        with audio_workspace() as scratch:
            report['owned_workspace']=str(scratch)
            binary = scratch / 'reference'
            flags = ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            command = [os.environ.get('CXX', 'c++'), '-std=c++17', *shlex.split(os.environ.get('CXXFLAGS', '')), *flags, '-Wall', '-Wextra', '-Werror', '-pedantic',
                       '-DDSP56K_FORCE_INTERPRETER', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                       '-I' + str(root / 'src/dsp_lab/include'), '-isystem', str(args.source),
                       '-isystem', str(args.source / 'asmjit/src'),
                       str(root / "tests/cpp/dsp56300_rounding_reference.cpp"), *map(str, libraries), '-lpthread', '-o', str(binary)]
            for name, argv in [('build', command), ('reference', [str(binary)])]:
                result = subprocess.run(argv, text=True, capture_output=True, timeout=600)
                report['runs'].append(dict(name=name, command=argv, exit=result.returncode,
                                           stdout=result.stdout, stderr=result.stderr))
                print(name, result.returncode, result.stdout, result.stderr, flush=True)
                if result.returncode or result.stderr:
                    raise ValueError(name + ' failed')
                if name == 'build':
                    report['compiled_probe_sha256'] = sha256(binary)
                if name == 'reference':
                    allowed = ('MemoryBuffer@213: MMU based DSP memory setup successful',
                               'Jit@154: No profiler detected',
                               'DISPUTE ', 'PASS manual_specification_RND runtime ')
                    if result.stdout.count(allowed[0]) != 1 or not all(
                            line.startswith(allowed) for line in result.stdout.splitlines()):
                        raise ValueError('Unexpected reference diagnostics or missing genuine MMU mapping')
                    if 'manual_original_V_disagreements=58980 ' not in result.stdout or 'original_V_clear_historical=1 manual_V_L_required=1 physical_hardware_unexecuted=1' not in result.stdout or 'cases=786432 ' not in result.stdout or 'raw56/fullSR/scaling012/RM01/bothAccumulators/unchangedPeer=1' not in result.stdout:
                        raise ValueError('Missing authentic rounding-domain witness counts')
            report['original_source_stable']=original_before=={str(p.relative_to(args.source)):sha256(p) for p in original_files}
            if not report['original_source_stable']:raise ValueError('Original source changed during qualification')
            report['source_stable'] = before == {str(p.relative_to(root)): sha256(p) for p in sources}
            if not report['source_stable']:
                raise ValueError('Source changed during qualification')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
