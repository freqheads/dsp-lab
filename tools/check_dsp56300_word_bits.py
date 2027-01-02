#!/usr/bin/env python3
"""Qualify raw24 data-register BSET against an explicit local interpreter.

Synthetic programs only; no firmware or network input. An exact original-model
witness is distinct from physical-hardware or independent vendor qualification.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace


def check_output(text):
    """Require every opcode/domain and actual retirement, never a fallback."""
    mmu = 'MemoryBuffer@213: MMU based DSP memory setup successful'
    jit = 'Jit@154: No profiler detected'
    lines = text.splitlines()
    if (text.count(mmu) != 1 or 'fallback' in text.lower() or
            lines.count(mmu) != 1 or lines.count(jit) != 1 or
            not all(line in (mmu, jit) or line.startswith((
                'OPCODE BSET_X0 ', 'PASS synthetic_word_bit_set ')) for line in lines)):
        raise ValueError('Genuine MMU and clean exact reference diagnostics required')
    opcodes = {}
    for line in text.splitlines():
        if line.startswith('OPCODE '):
            match = re.fullmatch(
                r'OPCODE BSET_X0 bit=(\d+) opcode=([0-9a-f]{6}) '
                r'words=1 cycles=2 text=(.+)', line)
            if (not match or int(match[1]) in opcodes or
                    'bset' not in match[3].lower() or 'x0' not in match[3].lower()):
                raise ValueError('Malformed or duplicate bit/opcode record')
            opcodes[int(match[1])] = match[2]
    if opcodes != {bit: f'{0x0ac460 | bit:06x}' for bit in range(24)}:
        raise ValueError('All24 exact ordinary X0 bit-set forms required')
    passes = [line for line in text.splitlines()
              if line.startswith('PASS synthetic_word_bit_set ')]
    if len(passes) != 1:
        raise ValueError('One complete reference result required')
    required = dict(cases=360448, positions=24, boundaryCases=294912,
                    randomCases=65536, literalFacts=24, fullCoreAndRaw16=1,
                    dataReads=0, writes=0, actualInstructions=360448,
                    actualModelCycles=720896, firmwareUsed=0, hardwareClaim=0)
    fields = passes[0].removeprefix('PASS synthetic_word_bit_set ').split(' ')
    values = {}
    for field in fields:
        match = re.fullmatch(r'([A-Za-z][A-Za-z0-9]*)=(0|[1-9][0-9]*)', field)
        if not match or match[1] in values:
            raise ValueError('Malformed or duplicate scalar reference field')
        values[match[1]] = int(match[2])
    if set(values) != set(required) | {'carry0', 'carry1'}:
        raise ValueError('Unknown or missing scalar reference fields')
    if any(values.get(k) != v for k, v in required.items()):
        raise ValueError('Missing exact domain, core state, retirement or scope')
    if (values.get('carry0', 0) <= 0 or values.get('carry1', 0) <= 0 or
            values['carry0'] + values['carry1'] != values['cases']):
        raise ValueError('Both contrasting previous-bit carry cases required')
    return values


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True,
                        help='Local DSP56300 source containing dsp56kEmu and asmjit')
    parser.add_argument('--build', type=Path, required=True,
                        help='Qualified build/dsp containing the three static libraries')
    parser.add_argument('--output', type=Path, required=True,
                        help='Fresh scalar/provenance receipt; generated scratch is removed')
    parser.add_argument('--ubsan', action='store_true')
    args = parser.parse_args()
    if args.output.exists():
        raise ValueError('Use a fresh output receipt')
    root = Path(__file__).resolve().parents[1]
    sources = [root / 'tests/cpp/dsp56300_word_bits_reference.cpp',
               root / 'src/dsp_lab/include/dsp_lab/runtime_word_bits.hpp',
               Path(__file__).resolve()]
    optional_test = root / 'tests/test_dsp56300_word_bits_reference.py'
    if optional_test.exists():
        sources.append(optional_test)
    before = {str(path.relative_to(root)): sha256(path) for path in sources}
    original_before = {str(path.relative_to(args.source)): sha256(path)
                       for path in sorted(args.source.rglob('*')) if path.is_file()}
    libraries = [args.build / part for part in (
        'dsp56kEmu/libdsp56kEmu.a', 'dsp56kBase/libdsp56kBase.a', 'asmjit/libasmjit.a')]
    build_root = args.build.parent
    provenance = build_root / 'provenance.json'
    cache, ninja = build_root / 'CMakeCache.txt', build_root / 'build.ninja'
    report = dict(
        scope='Synthetic ordinary raw24 data-register BSET only; prior data bit '
              'authors C, all other fullSR bits/core registers/raw16slots unchanged. '
              'All24bitpositions/all256CCR/scaling012 plus seeded random. '
              'No SR-register destination, firmware, memory-bus transfer, JIT, '
              'vendor or physical-hardware qualification; original model only',
        source_sha256=before, reference_sources_sha256=original_before,
        runs=[], ubsan=args.ubsan, reference_source=str(args.source.resolve()),
        reference_build=str(args.build.resolve()),
        python_executable=sys.executable, python_version=sys.version,
        synthetic_seed='0x563b5e7', boundary_cases=294912, random_cases=65536,
        bit_positions=24, admitted_scaling_bits=[0, 0x400, 0x800],
        actual_other_SR_profile=0xe803ff, known_inactive_peripherals=True)
    scratch = None
    try:
        qualified = json.loads(provenance.read_text())
        report['backend_provenance_sha256'] = sha256(provenance)
        report['original_build_config_sha256'] = {
            str(cache): sha256(cache), str(ninja): sha256(ninja)}
        report['libraries_sha256'] = {str(path.relative_to(build_root)): sha256(path)
                                      for path in libraries}
        if (not qualified.get('source_stable') or
                not all(token in qualified.get('mode_probe', {}).get('stdout', '')
                        for token in ('g_useJIT=false', 'FORCE_INTERPRETER', 'DSP56300_DEBUGGER=1')) or
                qualified.get('libraries_sha256') != report['libraries_sha256']):
            raise ValueError('Matching source-stable qualified DEBUGGER1 interpreter required')
        if ('-DDSP56K_FORCE_INTERPRETER' not in cache.read_text() or
                '-DDSP56300_DEBUGGER=1' not in ninja.read_text()):
            raise ValueError('Matching FORCE_INTERPRETER DEBUGGER1 build required')
        if (not qualified.get('source_sha256') or any(
                original_before.get(name) != wanted
                for name, wanted in qualified['source_sha256'].items())):
            raise ValueError('Original source does not match its qualified build')
        with audio_workspace() as scratch:
            report['owned_workspace'] = str(scratch)
            write_json(args.output, report)
            binary = scratch / 'reference'
            flags = (['-O1', '-g', '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-fno-omit-frame-pointer']
                     if args.ubsan else ['-O2'])
            command = [os.environ.get('CXX', 'c++'), '-std=c++17',
                       *shlex.split(os.environ.get('CXXFLAGS', '')), *flags,
                       '-Wall', '-Wextra', '-Werror', '-pedantic',
                       '-DDSP56K_FORCE_INTERPRETER', '-DDSP56300_DEBUGGER=1', '-DASMJIT_STATIC',
                       '-I' + str(root / 'src/dsp_lab/include'), '-isystem', str(args.source),
                       '-isystem', str(args.source / 'asmjit/src'),
                       str(sources[0]), *map(str, libraries), '-lpthread', '-o', str(binary)]
            for name, argv in [('build', command), ('reference', [str(binary)])]:
                try:
                    result = subprocess.run(argv, text=True, capture_output=True, timeout=600)
                except subprocess.TimeoutExpired as error:
                    report['runs'].append(dict(name=name, command=argv, exit=None,
                                               timed_out=True, timeout_seconds=600))
                    raise ValueError(name + ' exceeded its explicit timeout') from error
                report['runs'].append(dict(name=name, command=argv, exit=result.returncode,
                                           stdout=result.stdout, stderr=result.stderr))
                if name == 'build' and result.returncode == 0:
                    report['compiled_probe_sha256'] = sha256(binary)
                write_json(args.output, report)
                print(name, result.returncode, result.stdout, result.stderr, flush=True)
                if result.returncode or result.stderr:
                    raise ValueError(name + ' failed')
                if name == 'reference':
                    report['validated_output_counts'] = check_output(result.stdout)
            report['source_stable'] = before == {
                str(path.relative_to(root)): sha256(path) for path in sources}
            report['original_source_stable'] = original_before == {
                str(path.relative_to(args.source)): sha256(path)
                for path in sorted(args.source.rglob('*')) if path.is_file()}
            report['libraries_stable'] = report['libraries_sha256'] == {
                str(path.relative_to(build_root)): sha256(path) for path in libraries}
            if not all(report[name] for name in (
                    'source_stable', 'original_source_stable', 'libraries_stable')):
                raise ValueError('Qualified source or library changed during execution')
    except Exception as error:
        report['error'] = dict(type=type(error).__name__, message=str(error))
        raise
    finally:
        report['scratch_removed'] = scratch is None or not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == '__main__':
    main()
