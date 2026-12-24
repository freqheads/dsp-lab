"""Explicit-source optional CMSIS-DSP f32/f64 kernel build support (no downloads)."""
from pathlib import Path
import subprocess
from .provenance import sha256, write_json

F64_SOURCES = (
    'Source/FilteringFunctions/arm_fir_f64.c',
    'Source/FilteringFunctions/arm_fir_init_f64.c',
    'Source/FilteringFunctions/arm_fir_decimate_f64.c',
    'Source/FilteringFunctions/arm_fir_decimate_init_f64.c',
)

F32_SOURCES = tuple(path.replace("f64", "f32") for path in F64_SOURCES)


def _compile_fir(source, output, *, compiler=('cc',), flags=('-O2', '-ffp-contract=off', '-fno-fast-math'),
                neon=False, loop_unroll=True, expected_revision=None, timeout=120, sample_type="f64"):
    """Compile four owned external C sources into a NEW local output directory.

    source is an explicit CMSIS-DSP checkout. No source is fetched or changed.
    expected_revision optionally requires its exact Git HEAD; selected source,
    headers and licence hashes are always retained. compiler/flags are argv
    sequences, never shell text. HOST-style __GNUC_PYTHON__ removes a CMSIS
    Core dependency. neon is explicit (never inferred from the build machine).
    C/C++ callers must use the returned defines/includes consistently. This
    function neither links nor executes code and does not select CPU targets.
    Failures retain build.json and diagnostics and raise CalledProcessError.
    """
    source=Path(source).resolve();output=Path(output).resolve()
    if isinstance(compiler,str) or isinstance(flags,str) or not compiler:
        raise ValueError('compiler and flags must be argv sequences')
    files=[source/p for p in (F32_SOURCES if sample_type == "f32" else F64_SOURCES)]
    headers=[p for name in ('Include','PrivateInclude','ComputeLibrary/Include') for p in sorted((source/name).rglob('*.h'))]
    if not all(p.is_file() for p in [*files,source/'LICENSE']) or not headers:
        raise ValueError('Missing CMSIS-DSP '+sample_type+' sources, headers or licence')
    revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=source,text=True).strip()
    if expected_revision and revision!=expected_revision:
        raise ValueError('CMSIS-DSP HEAD differs from expected immutable revision')
    watched=[*files,*headers,source/'LICENSE']
    before={p.relative_to(source).as_posix():sha256(p) for p in watched}
    output.mkdir(parents=True,exist_ok=False)
    defines=['-D__GNUC_PYTHON__','-DDISABLEFLOAT16']
    if neon:defines+=['-DARM_MATH_NEON']
    if loop_unroll:defines+=['-DARM_MATH_LOOPUNROLL']
    includes=['-I'+str(source/p) for p in ('Include','PrivateInclude','ComputeLibrary/Include')]
    report={'cmsis_revision':revision,'source_files_sha256':before,'compiler':list(compiler),'flags':list(flags),
            'defines':defines,'include_flags':includes,'neon_requested':bool(neon),'loop_unroll':bool(loop_unroll),
            'scope':('f64 FIR has AArch64 Neon; f64 decimator at this revision uses scalar/unrolled C.' if sample_type == 'f64' else 'f32 FIR and decimator use NEON when explicitly enabled.'),
            'sample_type':sample_type,
            'commands':[],'objects':[],'status':'building'}
    failure=None
    try:
        for path in files:
            obj=output/(path.stem+'.o')
            cmd=[*compiler,'-std=c11',*flags,*defines,*includes,'-c',str(path),'-o',str(obj)]
            try:
                result=subprocess.run(cmd,capture_output=True,text=True,timeout=timeout)
            except subprocess.TimeoutExpired:
                report['commands'].append({'argv':cmd,'returncode':None,'timed_out':True,'timeout_seconds':timeout})
                raise
            report['commands'].append({'argv':cmd,'returncode':result.returncode,'diagnostics':result.stdout+result.stderr})
            if result.returncode:raise subprocess.CalledProcessError(result.returncode,cmd,result.stdout,result.stderr)
            report['objects'].append({'path':str(obj),'sha256':sha256(obj)})
        if before!={p.relative_to(source).as_posix():sha256(p) for p in watched}:
            raise RuntimeError('CMSIS-DSP source changed during build')
        report['status']='PASS'
    except Exception as exc:
        failure=exc;report.update(status='FAIL',error=str(exc))
    write_json(output/'build.json',report)
    if failure:raise failure
    return report


def compile_f64(source, output, **kwargs):
    """Compile the f64 FIR kernels; see compile_fir for build policies."""
    return _compile_fir(source, output, sample_type='f64', **kwargs)


def compile_f32(source, output, **kwargs):
    """Compile the f32 FIR kernels; see compile_fir for build policies."""
    return _compile_fir(source, output, sample_type='f32', **kwargs)


def compile_fir(source, output, *, sample_type='f64', **kwargs):
    """Compile explicit pinned sources, never fetch or modify them.

    sample_type is f32 or f64. compiler and flags are argv sequences; neon and
    loop_unroll are explicit booleans. expected_revision verifies Git HEAD.
    The returned defines/includes must also be used by the C++ consumer.
    Output must be fresh. Diagnostics/source/object hashes remain in build.json
    on success or failure; caller owns eventual artifact cleanup.
    """
    if sample_type not in ('f32', 'f64'):
        raise ValueError('sample_type must be f32 or f64')
    return _compile_fir(source, output, sample_type=sample_type, **kwargs)
