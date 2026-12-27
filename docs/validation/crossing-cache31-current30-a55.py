"""Compile/inspect the existing cache kernel under bound A55 policies; never run.

SDK link-only DSO/export flags and VoxShift definitions are not kernel inputs.
The actual production arithmetic/codegen flags and target come from the frozen
current30 SDK command. Existing DSP Lab workspaces remove binaries/cache/assembly.
"""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import time
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'docs/validation/crossing-cache31-current30-a55.json'
QUAL30 = Path('/private/tmp/voxshift-interleave30-qualification')


def ident(path):
    path = Path(path).resolve(strict=True)
    return {'path': str(path), 'sha256': sha256(path)}


def function(text, name):
    match = re.search(r'(?m)^(_ZNK7dsp_lab7runtime19CrossingPeriodHints' + str(len(name)) + name + r'[^:\n]*):', text)
    if match is None:
        raise ValueError('Expected retained assembly boundary missing: ' + name)
    end = text.index('.Lfunc_end', match.end())
    body = text[match.start():end]
    opcodes = re.findall(r'(?m)^\s+([a-z][a-z0-9.]*)\s', body)
    scalar = re.findall(r'\bfmadd\s+(d\d+),\s*(d\d+),\s*(d\d+),\s*(d\d+)', body)
    lines = body.splitlines()
    excerpts = []
    for index, line in enumerate(lines):
        if re.search(r'\b(fmadd|fmla)\b', line) or ('fmul' in line and len(excerpts) < 2):
            excerpts.append('\n'.join(lines[max(0,index-2):index+4]))
    return {'symbol': match.group(1), 'body_sha256': hashlib.sha256(body.encode()).hexdigest(),
            'static_opcode_counts': {op: opcodes.count(op) for op in ('fdiv','fmadd','fmla','fmul','fadd','fsub','ld2','st2')},
            'scalar_square_fused_accumulator_present': any(a == d and b == c for a,b,c,d in scalar),
            'arithmetic_excerpts': excerpts[-8:]}


def main():
    if OUT.exists():
        raise FileExistsError(OUT)
    binding_path = QUAL30 / 'source-binding30.json'
    witness_path = QUAL30 / 'witness-build30-production.json'
    log_path = QUAL30 / 'candidate-build30.log'
    binding = json.loads(binding_path.read_text())
    witness = json.loads(witness_path.read_text())
    prefix = witness['builds']['candidate-arm64']['argv'][:4]
    if prefix[1:] != ['-m','ziglang','c++']:
        raise ValueError('Bound current30 Zig launch required')
    for name in ('python','zig','ziglang_init','ziglang_main'):
        if ident(binding['compiler_files'][name]['path']) != binding['compiler_files'][name]:
            raise ValueError('Bound current30 tool changed: ' + name)
    lines = [line.strip()[2:] for line in log_path.read_text().splitlines()
             if line.strip().startswith('$ ') and '-target aarch64-linux-gnu.2.31' in line]
    if len(lines) != 1:
        raise ValueError('One actual current30 ARM SDK command required')
    sdk_argv = shlex.split(lines[0])
    codegen = {'-std=c++17','-fPIC','-fvisibility=hidden','-fvisibility-inlines-hidden',
               '-ffunction-sections','-fdata-sections','-Wall','-Wextra','-O2'}
    flags = [value for value in sdk_argv if value in codegen]
    target = ['-target',sdk_argv[sdk_argv.index('-target')+1],next(v for v in sdk_argv if v.startswith('-mcpu='))]
    if set(flags) != codegen or target != ['-target','aarch64-linux-gnu.2.31','-mcpu=cortex_a55']:
        raise ValueError('Actual A55 production flag set differs')
    module_path = ROOT / 'tests/test_runtime_period_hints_cache.py'
    spec = importlib.util.spec_from_file_location('cache31_current30_reference_source', module_path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    record = {'schema':'crossing-cache31-current30-a55-compile-v1','status':'building',
              'timed':False,'target_execution':False,'started_unix':time.time(),
              'driver':ident(Path(__file__)),
              'binding30':ident(binding_path),'production_witness30':ident(witness_path),
              'actual_SDK_log':ident(log_path),'actual_SDK_argv':sdk_argv,
              'kernel_codegen_flags':flags,'target_flags':target,'compiler_files':binding['compiler_files'],
              'source':ident(ROOT/'tests/cpp/runtime_period_hints_cache_test.cpp'),
              'assembly_source':ident(ROOT/'tests/cpp/runtime_period_hints_cache_assembly.cpp'),
              'header':ident(get_include()/'dsp_lab/runtime_period_hints.hpp'),
              'preserved_Neumaier30':ident(get_include()/'dsp_lab/runtime_pitch_neumaier.hpp'),
              'cases':{},'cleanup':{},
              'limits':'Compile and static instruction-tree inspection only. No ARM process execution, consumer or callback/CPU admission. SDK link-only shared/export/strip options and plugin definitions intentionally omitted from the standalone kernel executable.'}
    previous_path = OUT.parent/'crossing-cache31-current30-a55-failures/attempt1.json'
    previous = json.loads(previous_path.read_text())
    for key in ('binding30','production_witness30','actual_SDK_log','kernel_codegen_flags',
                'target_flags','compiler_files','source','assembly_source','header','preserved_Neumaier30'):
        if previous[key] != record[key]:
            raise ValueError('Passed production contract inputs changed: '+key)
    passed_contract = previous['cases']['production']['builds']['contract']
    if passed_contract['returncode'] != 0 or passed_contract.get('ELF64_AArch64') is not True or passed_contract['compiled_shared_headers'].get('runtime_period_hints.hpp') != record['header']['sha256']:
        raise ValueError('Exact prior production contract compile required')
    record['resumed_after_tooling_failure'] = ident(previous_path)
    workspaces = []
    try:
        version = subprocess.run(prefix[:3]+['version'],capture_output=True,text=True,timeout=30,
                                 env=dict(os.environ,PYTHONDONTWRITEBYTECODE='1'))
        record['actual_zig_version'] = {'argv':list(version.args),'returncode':version.returncode,
                                      'stdout':version.stdout,'stderr':version.stderr}
        if version.returncode != 0 or version.stdout.strip() != '0.13.0':
            raise ValueError('Actual bound Zig version failed')
        for policy in ('production','off'):
            with audio_workspace() as scratch:
                workspaces.append(str(scratch))
                reference = scratch/'reference29.hpp'
                reference.write_text(module.original_header())
                reference_digest = sha256(reference)
                if reference_digest != module.OLD_SHA:
                    raise ValueError('Exact unchanged period-hints reference required')
                env = dict(os.environ,PYTHONDONTWRITEBYTECODE='1',
                           ZIG_GLOBAL_CACHE_DIR=str(scratch/'zig-global'),
                           ZIG_LOCAL_CACHE_DIR=str(scratch/'zig-local'))
                common = prefix + flags + target + ['-I'+str(get_include())]
                if policy == 'off':
                    common += ['-ffp-contract=off']
                entry = record['cases'][policy] = {'reference_sha256':reference_digest,'builds':{}}
                for kind, source in (('contract',ROOT/'tests/cpp/runtime_period_hints_cache_test.cpp'),
                                     ('assembly',ROOT/'tests/cpp/runtime_period_hints_cache_assembly.cpp')):
                    if policy == 'production' and kind == 'contract':
                        entry['builds'][kind] = dict(passed_contract, reused_from=ident(previous_path))
                        write_json(OUT,record)
                        continue
                    output = scratch/('contract' if kind=='contract' else 'kernel.s')
                    depfile = scratch/(kind+'.d')
                    command = common + (['-DDSP_LAB_CROSSING_REFERENCE_HEADER="'+str(reference)+'"'] if kind=='contract' else ['-S'])
                    if kind == 'contract':
                        command += ['-MD','-MF',str(depfile)]
                    command += [str(source),'-o',str(output)]
                    result = subprocess.run(command,capture_output=True,text=True,timeout=240,env=env)
                    row = {'argv':list(result.args),'returncode':result.returncode,
                           'stdout':result.stdout,'stderr':result.stderr,'source':ident(source)}
                    entry['builds'][kind] = row
                    write_json(OUT,record)
                    if result.returncode != 0:
                        raise RuntimeError('A55 compile failed: '+policy+'/'+kind)
                    row['output'] = ident(output)
                    row['bytes'] = output.stat().st_size
                    row['retained'] = False
                    if kind == 'contract':
                        row['depfile_sha256'] = sha256(depfile)
                        paths = shlex.split(depfile.read_text().replace('\\\n',' ').split(': ',1)[1])
                        row['dependency_paths'] = paths
                        row['compiled_shared_headers'] = {Path(p).name:sha256(p) for p in paths if str(get_include())+'/' in p}
                        if row['compiled_shared_headers'].get('runtime_period_hints.hpp') != record['header']['sha256']:
                            raise ValueError('Actual A55 dependency header mismatch')
                        with output.open('rb') as stream:
                            head = stream.read(20)
                        row['ELF64_AArch64'] = head[:5]==b'\x7fELF\x02' and int.from_bytes(head[18:20],'little')==183
                        if not row['ELF64_AArch64']:
                            raise ValueError('Actual AArch64 ELF required')
                    else:
                        row['header_after_compile'] = ident(get_include()/'dsp_lab/runtime_period_hints.hpp')
                        row['header_identity_evidence'] = 'Explicit include directory and unchanged header identity around assembly compile; the separate contract build retains actual MD dependency proof. No assembly depfile claimed.'
                        if row['header_after_compile'] != record['header']:
                            raise ValueError('Assembly header changed during compilation')
                        text = output.read_text()
                        row['functions'] = {name:function(text,name) for name in ('verify','verifyCached')}
                        for observed in row['functions'].values():
                            if observed['scalar_square_fused_accumulator_present'] != (policy=='production'):
                                raise ValueError('Expected production/off scalar contraction tree missing')
                    write_json(OUT,record)
            record['cleanup'][policy] = {'workspace':str(scratch),'removed':not scratch.exists()}
            if scratch.exists():
                raise RuntimeError('Owned A55 compiler workspace remains')
        record['status'] = 'passed_A55_compile_and_static_contraction_review_only'
    except BaseException as error:
        record.update(status='failed_retained',error=repr(error))
        raise
    finally:
        record['all_owned_workspaces_removed'] = all(not Path(p).exists() for p in workspaces)
        record['ended_unix'] = time.time()
        write_json(OUT,record)
    print(OUT)


if __name__ == '__main__':
    main()
