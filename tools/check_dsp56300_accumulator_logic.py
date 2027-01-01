#!/usr/bin/env python3
"""Qualify pure middle-word AND and one-bit LSL/LSR against a local interpreter.

Inputs are synthetic; no firmware, plugin, network, JIT, variable-count or
parallel-transfer behavior is included. The original interpreter is a named
historical model, not independent physical-hardware or vendor qualification.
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
    """Reject a fallback, unrelated diagnostic, missing control or wrong form."""
    mmu = 'MemoryBuffer@213: MMU based DSP memory setup successful'
    allowed = (mmu, 'Jit@154: No profiler detected', 'OPCODE ',
               'PASS synthetic_accumulator_logic ')
    if (text.count(mmu) != 1 or 'fallback' in text.lower() or
            not all(line.startswith(allowed) for line in text.splitlines())):
        raise ValueError('Genuine MMU mapping and clean reference diagnostics required')
    expected = {
        ('AND', 'A'): ('0140c6', '2'), ('AND', 'B'): ('0140ce', '2'),
        ('LSL1', 'A'): ('200033', '1'), ('LSL1', 'B'): ('20003b', '1'),
        ('LSR1', 'A'): ('200023', '1'), ('LSR1', 'B'): ('20002b', '1'),
    }
    actual = {}
    for line in text.splitlines():
        if line.startswith('OPCODE '):
            match = re.fullmatch(
                r'OPCODE (AND|LSL1|LSR1) target=([AB]) opcode=([0-9a-f]{6}) '
                r'words=([12]) text=(.+)', line)
            if not match or (match[1], match[2]) in actual:
                raise ValueError('Malformed or duplicate opcode authentication')
            actual[match[1], match[2]] = (match[3], match[4])
    if actual != expected:
        raise ValueError('Missing exact A/B long-AND or bare one-bit shift forms')
    passes = [line for line in text.splitlines()
              if line.startswith('PASS synthetic_accumulator_logic ')]
    if len(passes) != 1:
        raise ValueError('One complete logic qualification result required')
    tokens = dict(re.findall(r'(\w+)=(\d+)', passes[0]))
    required = dict(AND_cases='786528', LSL1_cases='786504', LSR1_cases='786504',
                    total_cases='2359536', literal_controls='240', all_CCR_cells='1',
                    all_SP_SC_cells='1',
                    pure_ALU_no_parallel_transfer='1', variable_count_unqualified='1',
                    original_model_only='1', hardware_unexecuted='1')
    if any(tokens.get(name) != value for name, value in required.items()):
        raise ValueError('Missing exact synthetic domains or explicit scope limits')
    for name in ('zero_middle_nonzero_raw', 'middle_sign_differs_raw',
                 'exact_checks', 'native_api_checks'):
        if int(tokens.get(name, '0')) <= 0:
            raise ValueError('Missing independent middle-word or native controls')
    if ('raw56/fullSR/scaling012/RM01/bothAccumulators/unchangedPeerAndAliases/'
            'unchanged_context30/packedSlots16/actualSP_SC5/PC_retirement=1') not in passes[0]:
        raise ValueError('Missing complete register/context and retirement checks')
    return tokens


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
    sources = [root / 'tests/cpp/dsp56300_accumulator_logic_reference.cpp',
               root / 'src/dsp_lab/include/dsp_lab/runtime_accumulator_logic.hpp',
               root / 'src/dsp_lab/include/dsp_lab/runtime_accumulator_flags.hpp',
               Path(__file__).resolve()]
    optional_test = root / 'tests/test_dsp56300_accumulator_logic_reference.py'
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
        scope='Synthetic pure-ALU long-immediate middle24 AND and bare one-bit '
              'middle24 LSL/LSR; independent literal/manual raw56+fullSR, both '
              'accumulators, valid scaling/RM, preserved peer/aliases/context30/'
              'packed16 slots, actual independent SP/SC5 and PC/retirement. '
              'No firmware, parallel transfer, variable count, JIT, vendor or '
              'physical-hardware qualification; historical original model only',
        source_sha256=before, reference_sources_sha256=original_before,
        runs=[], ubsan=args.ubsan, reference_source=str(args.source.resolve()),
        reference_build=str(args.build.resolve()),
        python_executable=sys.executable, python_version=sys.version,
        synthetic_seed='0x56300a1d34',
        random_histories_per_operation_scaling_rounding=65536,
        literal_rows=20, actual_SP_values=16, actual_SC5_values=32,
        admitted_scaling_bits=[0, 0x400, 0x800], admitted_RM_bits=[0, 0x200000],
        rejected_mode_bits=0x124000, reserved_scaling_bits=0xc00)
    scratch = None
    try:
        qualified = json.loads(provenance.read_text())
        report['backend_provenance_sha256'] = sha256(provenance)
        report['original_build_config_sha256'] = {
            str(cache): sha256(cache), str(ninja): sha256(ninja)}
        report['libraries_sha256'] = {str(path.relative_to(build_root)): sha256(path)
                                      for path in libraries}
        if (not qualified.get('source_stable') or
                qualified.get('mode_probe', {}).get('stdout') !=
                'PASS g_useJIT=false FORCE_INTERPRETER\n' or
                qualified.get('libraries_sha256') != report['libraries_sha256']):
            raise ValueError('Matching source-stable qualified DEBUGGER0 interpreter required')
        if ('-DDSP56K_FORCE_INTERPRETER' not in cache.read_text() or
                '-DDSP56300_DEBUGGER=0' not in ninja.read_text()):
            raise ValueError('Matching FORCE_INTERPRETER DEBUGGER0 build required')
        if (not qualified.get('source_sha256') or any(
                original_before.get(name) != wanted
                for name, wanted in qualified['source_sha256'].items())):
            raise ValueError('Original source does not match its qualified build')
        with audio_workspace() as scratch:
            report['owned_workspace'] = str(scratch)
            write_json(args.output, report)
            binary = scratch / 'reference'
            flags = (['-O1', '-fsanitize=undefined', '-fno-sanitize-recover=all']
                     if args.ubsan else ['-O2'])
            command = [os.environ.get('CXX', 'c++'), '-std=c++17',
                       *shlex.split(os.environ.get('CXXFLAGS', '')), *flags,
                       '-Wall', '-Wextra', '-Werror', '-pedantic',
                       '-DDSP56K_FORCE_INTERPRETER', '-DDSP56300_DEBUGGER=0', '-DASMJIT_STATIC',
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
