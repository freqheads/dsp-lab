#!/usr/bin/env python3
"""Optional architecture-only accumulator/status comparison with DSP56300."""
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
    sources = [root / 'src/dsp_lab/include/dsp_lab/runtime_accumulator_flags.hpp',
               root / 'tests/cpp/dsp56300_accumulator_flags_reference.cpp', Path(__file__)]
    libraries = [args.build / part for part in (
        'dsp56kEmu/libdsp56kEmu.a', 'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
    before = {str(p.relative_to(root)): sha256(p) for p in sources}
    report = dict(scope='Architecture-only explicit accumulator56/status helper; bounded fractional MAC, no firmware/hardware claim',
                  source_sha256=before, libraries_sha256={str(p): sha256(p) for p in libraries},
                  runs=[], ubsan=args.ubsan,
                  variable_shift_scope='Raw24 control word, low6 unsigned left count0..63, result/N/V only; interpreter-only, no JIT/hardware/fullSR claim',
                  variable_right_shift_scope='Raw56 accumulator/raw24 count, low6 unsigned right count0..63, accumulator only; original literal ASR X0,A,A, no incoming/returnedCCR or consumer/JIT/hardware claim',
                  reference_sources_sha256={str(p): sha256(p) for p in (args.source/'dsp56kEmu/dsp.h', args.source/'dsp56kEmu/dsp_ops_alu.inl')})
    scratch = None
    try:
        with audio_workspace() as scratch:
            binary = scratch / 'reference'
            flags = ['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all'] if args.ubsan else ['-O2']
            command = [os.environ.get('CXX', 'c++'), '-std=c++17', *shlex.split(os.environ.get('CXXFLAGS', '')), *flags, '-Wall', '-Wextra', '-Werror', '-pedantic',
                       '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
                       '-I' + str(root / 'src/dsp_lab/include'), '-isystem', str(args.source),
                       '-isystem', str(args.source / 'asmjit/src'),
                       str(sources[1]), *map(str, libraries), '-lpthread', '-o', str(binary)]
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
                               'PASS architecture-only accumulator56 arithmetic/status reference ')
                    if result.stdout.count(allowed[0]) != 1 or not all(
                            line.startswith(allowed) for line in result.stdout.splitlines()):
                        raise ValueError('Unexpected reference diagnostics or missing genuine MMU mapping')
                    if 'admitted_scenarios=' not in result.stdout or 'rejected_wide_MAC=' not in result.stdout:
                        raise ValueError('Missing explicit admitted/rejected domain counts')
            report['source_stable'] = before == {str(p.relative_to(root)): sha256(p) for p in sources}
            if not report['source_stable']:
                raise ValueError('Source changed during qualification')
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
