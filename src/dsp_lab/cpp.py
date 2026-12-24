"""Locate the optional portable C++17 headers and CMake package in any installation."""
from pathlib import Path


def get_include() -> Path:
    """Return the directory to pass to a C++ compiler's -I option."""
    return Path(__file__).with_name('include')


def cmake_dir() -> Path:
    """Return the directory to pass as -DDSPLab_DIR=... to CMake."""
    return Path(__file__).with_name('cmake')


def include_flags() -> list[str]:
    """Return compiler argument tokens for the installed C++ headers.

    Pass the returned list directly to a compiler subprocess (never shell-join
    it). Paths containing spaces remain one argument. Does not fetch or copy
    headers, allocate native state, or require Python in a compiled plugin.
    """
    return ['-I' + str(get_include())]


def vital_include_flags(framework_dir: Path) -> list[str]:
    """Validate an explicit external Vital pin and return compiler argv tokens.

    ``framework_dir`` contains upstream ``poly_values.h``. The installed source
    lock fixes its origin/revision and SHA256; missing or different bytes raise
    ValueError before compilation. No file is downloaded, copied or modified.
    The returned opt-in, exact-header and system-include tokens are passed as a
    list to a compiler; use shlex.join only when a shell recipe is unavoidable.
    They add the optional GPL-3.0-or-later dependency to the consuming binary;
    see docs/VITAL_RUNTIME.md for arithmetic and distribution contracts. This
    setup-only check neither selects a processing stage nor alters FP flags.
    """
    import hashlib
    import json
    framework = Path(framework_dir).resolve()
    header = framework / 'poly_values.h'
    if not header.is_file():
        raise ValueError('Vital framework directory must contain poly_values.h')
    lock = json.loads((cmake_dir()/'vital-source-lock.json').read_text())
    if hashlib.sha256(header.read_bytes()).hexdigest() != lock['poly_values_sha256']:
        raise ValueError('Vital poly_values.h SHA256 mismatch; use the pinned external source')
    # A quoted #include macro names the checked file, even if another include
    # directory contains an unrelated poly_values.h. C++ accepts forward slashes
    # on Windows; reject characters that cannot form a safe header-name token.
    name = header.as_posix()
    if any(character in name for character in ('"', '\n', '\r')):
        raise ValueError('Vital header path cannot contain quotes or newlines')
    return ['-DDSP_LAB_ENABLE_VITAL=1',
            '-DDSP_LAB_VITAL_HEADER_PATH="' + name + '"',
            '-isystem', str(framework)]


def runtime_mounts(mounts) -> list:
    """Return SDK-style (host, guest) mounts including installed runtime headers.

    Existing mounts are retained; the explicit header mount maps to
    /dsp-lab-include and longest host paths come first for nested-path
    translation. The input iterable is not mutated. No container is started and
    no directory is copied. Intended for builders that mount external include
    directories when compiling inside Docker/Podman.
    """
    result = list(mounts)
    mount = (str(get_include().resolve()), '/dsp-lab-include')
    if mount not in result:
        result.append(mount)
    return sorted(result, key=lambda item: -len(item[0]))


def run_mpc_build(sdk: Path, arguments: list[str], *, extra_flags=(), optimization=None, target_flags=None):
    """Invoke an external MPC SDK builder with installed headers and explicit flags.

    ``sdk`` is its checkout directory; ``arguments`` are the builder's argv
    tokens including the plugin path. ``extra_flags`` are compiler argv tokens,
    appended last after the shared include path. The SDK file is never edited.
    Optional optimization is O1/O2/O3/Os/Oz for release only; SDK debug flags
    are preserved. The selected release flag is applied after SDK flag assembly.
    target_flags optionally maps native/arm32/arm64 to argv sequences appended
    only inside the corresponding build method. This allows external objects,
    defines and includes to differ by target without changing the SDK checkout.
    Values are copied; flags never leak between sequential builds or failures.
    External source/object paths and container mounts remain the caller's policy.
    Raises ValueError if its COMMON_FLAGS/main/Builder interface is incompatible.
    Returns the builder's result; build failures retain the builder's behavior.
    This setup-only API imports the user-selected SDK Python code in process.
    """
    import importlib.util
    import sys
    if optimization not in (None,"O1","O2","O3","Os","Oz"):
        raise ValueError("unsupported release optimization")
    targets = {}
    for name, values in (target_flags or {}).items():
        if name not in ('native', 'arm32', 'arm64') or isinstance(values, str):
            raise ValueError('target_flags requires native/arm32/arm64 argv sequences')
        values = tuple(values)
        if not all(isinstance(value, str) for value in values) or any(value in ('-Ofast', '-ffast-math') for value in values):
            raise ValueError('target_flags requires string tokens without unsafe math flags')
        targets[name] = values
    source = Path(sdk).resolve() / 'tools/build.py'
    if not source.is_file():
        source = Path(sdk).resolve() / 'scripts/build.py'
    spec = importlib.util.spec_from_file_location('dsp_lab_external_mpc_builder', source)
    if spec is None or spec.loader is None or not source.is_file():
        raise ValueError('MPC SDK build.py is unavailable')
    module = importlib.util.module_from_spec(spec)
    previous = sys.dont_write_bytecode
    sys.dont_write_bytecode = True
    try:
        spec.loader.exec_module(module)
    finally:
        sys.dont_write_bytecode = previous
    flags = getattr(module, 'COMMON_FLAGS', None)
    if not isinstance(flags, list) or not all(isinstance(f, str) for f in flags) or not callable(getattr(module, 'main', None)):
        raise ValueError('MPC SDK build interface changed; review the build recipe')
    if '-ffast-math' in flags or '-Ofast' in flags:
        raise ValueError('SDK flags conflict with the reviewed floating-point recipe')
    if optimization is not None:
        builder = getattr(module,'Builder',None)
        if not isinstance(builder,type) or not callable(getattr(builder,'common_flags',None)):
            raise ValueError('SDK Builder.common_flags interface changed')
        class OptimizationBuilder(builder):
            def common_flags(self):
                assembled=super().common_flags()
                if not isinstance(assembled,list) or not all(isinstance(x,str) for x in assembled):
                    raise ValueError('SDK common_flags result changed')
                if self.args.debug:
                    return assembled
                if '-Ofast' in assembled or '-ffast-math' in assembled:
                    raise ValueError('SDK returned unsafe math flags')
                levels={'-O0','-O1','-O2','-O3','-Os','-Oz','-Og'}
                return [x for x in assembled if x not in levels]+['-'+optimization]
        module.Builder=OptimizationBuilder
    if targets:
        builder = getattr(module, 'Builder', None)
        if not isinstance(builder, type) or not all(callable(getattr(builder, name, None)) for name in ('common_flags', 'build_native', 'build_arm')):
            raise ValueError('SDK target build interface changed')
        class TargetBuilder(builder):
            def common_flags(self):
                return super().common_flags() + list(targets.get(getattr(self, '_dsp_lab_target', None), ()))
            def _for_target(self, target, operation, *args, **kwargs):
                previous = getattr(self, '_dsp_lab_target', None)
                self._dsp_lab_target = target
                try:
                    return operation(*args, **kwargs)
                finally:
                    self._dsp_lab_target = previous
            def build_native(self, *args, **kwargs):
                return self._for_target('native', super().build_native, *args, **kwargs)
            def build_arm(self, target, *args, **kwargs):
                return self._for_target(target, super().build_arm, target, *args, **kwargs)
        module.Builder = TargetBuilder
    module.COMMON_FLAGS = flags + include_flags() + list(extra_flags)
    # SDK container builds also need the external installed include directory.
    # Adapt only the loaded module; the SDK and installed headers stay intact.
    if hasattr(module, 'Docker'):
        class RuntimeDocker(module.Docker):
            def __init__(self, *args, **kwargs):
                super().__init__(*args, **kwargs)
                self.mounts = runtime_mounts(self.mounts)
        module.Docker = RuntimeDocker
    return module.main(list(map(str, arguments)))


def compare_programs(source: Path, reference_includes, candidate_includes, *,
                     compiler='c++', flags=('-std=c++17', '-O2'), candidate_flags=None, arguments=(),
                     timeout=120.0) -> dict:
    """Compile one deterministic probe against two implementations and compare bytes.

    ``source`` is an absolute/relative C++ source file; each includes iterable
    supplies include directories in priority order. ``flags`` and ``arguments``
    are argv tokens passed without shell evaluation. The probe writes its
    deterministic result stream to stdout and diagnostics to stderr. Each
    program runs in an independent scratch directory with identical arguments.
    Optional candidate_flags replaces flags for the candidate only.
    No gain, latency, polarity or normalization fitting is applied. Stderr is
    returned separately. Raises subprocess.CalledProcessError on compile/run
    failure and subprocess.TimeoutExpired on timeout (seconds per process).
    Temporary sources/binaries/results are removed on success and failure.
    Returns equality, byte counts, output and actual binary SHA256s, first differing byte, compiler
    version, source hash and build argv. This verifies the supplied probe and
    platform, not listening acceptance or arbitrary host/device behavior.
    """
    import hashlib
    import subprocess
    from .workspace import audio_workspace
    from .provenance import sha256
    source = Path(source).resolve()
    flags = list(map(str, flags))
    candidate_flags = flags if candidate_flags is None else list(map(str,candidate_flags))
    version = subprocess.run([str(compiler), '--version'], check=True,
                             capture_output=True, text=True, timeout=timeout).stdout.splitlines()[0]
    records = []
    with audio_workspace() as scratch:
        outputs = []
        for label, includes, variant_flags in [('reference', reference_includes, flags), ('candidate', candidate_includes, candidate_flags)]:
            directory = scratch / label
            directory.mkdir()
            binary, output = directory / 'probe', directory / 'result.bin'
            command = [str(compiler), *variant_flags, *['-I' + str(Path(p).resolve()) for p in includes],
                       str(source), '-o', str(binary)]
            built = subprocess.run(command, check=True, capture_output=True, text=True, timeout=timeout)
            binary_sha256 = sha256(binary)
            with output.open('wb') as stream:
                ran = subprocess.run([str(binary), *map(str, arguments)], cwd=directory,
                                     stdout=stream, stderr=subprocess.PIPE, check=True, timeout=timeout)
            records.append({'variant': label, 'build_argv': command,
                            'build_diagnostics': built.stderr,
                            'binary_sha256': binary_sha256,
                            'stderr': ran.stderr.decode('utf-8', errors='replace'),
                            'bytes': output.stat().st_size, 'sha256': sha256(output)})
            outputs.append(output)
        first = None
        offset = 0
        with outputs[0].open('rb') as a, outputs[1].open('rb') as b:
            while True:
                left, right = a.read(65536), b.read(65536)
                if left != right:
                    shared = min(len(left), len(right))
                    first = offset + next((i for i in range(shared) if left[i] != right[i]), shared)
                    break
                if not left:
                    break
                offset += len(left)
        from . import __version__
        runtime_headers = {p.name: sha256(p) for p in sorted((get_include()/'dsp_lab').glob('runtime*.hpp'))}
        return {'equal': first is None, 'first_differing_byte': first,
                'dsp_lab_version': __version__, 'runtime_headers_sha256': runtime_headers,
                'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
                'compiler': version, 'variants': records}


def compare_git_revision(source: Path, repository: Path, revision: str, *,
                         source_paths=('include',), include_subdirs=('include',),
                         extra_includes=(), compiler='c++',
                         flags=('-std=c++17', '-O2'), arguments=(), timeout=120.0) -> dict:
    """Compare a working tree probe with an immutable Git source revision.

    Exports only tracked C/C++ source/header files below ``source_paths`` into
    an owned temporary directory. ``include_subdirs`` are relative to both
    exported and working roots. ``extra_includes`` supply shared external
    dependencies to both builds. No checkout, index, branch or SDK is changed;
    no Git network operation is performed. The reference commit must exist
    locally. Symlinks/nonregular archive members and escaping paths are rejected.
    Returns compare_programs' report plus the full reference commit and exported
    source SHA256s. Exceptions and timeouts follow compare_programs; invalid
    relative paths raise ValueError. This is source parity at one explicit build
    recipe; it is not a vendor-reference or device qualification API.
    """
    import subprocess
    import tarfile
    from .workspace import audio_workspace
    from .provenance import sha256
    import os
    repository = Path(repository).resolve()
    source = Path(source).resolve()
    # A partial clone must fail on unavailable objects instead of implicitly
    # contacting a promisor remote during an otherwise read-only comparison.
    git_env = dict(os.environ, GIT_NO_LAZY_FETCH='1')
    def relative(value):
        path = Path(value)
        if path.is_absolute() or '..' in path.parts or not path.parts:
            raise ValueError('source/include paths must stay inside the repository')
        return str(path)
    paths = [relative(p) for p in source_paths]
    subdirs = [relative(p) for p in include_subdirs]
    commit = subprocess.check_output(['git', '-C', str(repository), 'rev-parse',
                                     '--verify', str(revision) + '^{commit}'], text=True, timeout=timeout, env=git_env).strip()
    names = subprocess.check_output(['git', '-C', str(repository), 'ls-tree', '-r',
                                    '--name-only', commit, '--', *paths], text=True, timeout=timeout, env=git_env).splitlines()
    names = [n for n in names if Path(n).suffix in ('.h', '.hpp', '.hh', '.hxx', '.c', '.cc', '.cpp', '.inc')]
    if not names:
        raise ValueError('reference contains no C/C++ sources at the requested paths')
    with audio_workspace() as scratch:
        archive = scratch / 'reference.tar'
        with archive.open('wb') as output:
            subprocess.run(['git', '-C', str(repository), 'archive', '--format=tar', commit, '--', *names],
                           stdout=output, stderr=subprocess.PIPE, check=True, timeout=timeout, env=git_env)
        exported = scratch / 'reference'
        exported.mkdir()
        with tarfile.open(archive) as tar:
            for member in tar:
                name = relative(member.name)
                if member.isdir():
                    continue
                if not member.isfile():
                    raise ValueError('reference source archive must contain only regular files')
                destination = exported / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(member) as data:
                    destination.write_bytes(data.read())
        report = compare_programs(source, [exported/p for p in subdirs] + list(extra_includes),
                                  [repository/p for p in subdirs] + list(extra_includes),
                                  compiler=compiler, flags=flags, arguments=arguments, timeout=timeout)
        report['reference_commit'] = commit
        report['reference_sources_sha256'] = {n: sha256(exported/n) for n in names}
        report['candidate_sources_sha256'] = {n: sha256(repository/n) for n in names if (repository/n).is_file()}
        return report


if __name__ == '__main__':
    import sys
    if len(sys.argv) < 3:
        raise SystemExit('usage: python -m dsp_lab.cpp SDK PROJECT [builder arguments]')
    raise SystemExit(run_mpc_build(Path(sys.argv[1]), sys.argv[2:]))


def benchmark_programs(source: Path, reference_includes, candidate_includes, *,
                       compiler='c++', flags=('-std=c++17', '-O2'), candidate_flags=None, arguments=(),
                       repetitions=5, warmups=1, timeout=120.0) -> dict:
    """Time two builds of one finite deterministic workload in serial pairs.

    By default include paths select implementations and compiler flags match.
    Optional candidate_flags explicitly replaces flags for the candidate only.
    Each process runs the complete caller-defined workload. Warmup runs are
    discarded; measured pair order alternates reference-first/candidate-first.
    Wall seconds include process startup/teardown and OS scheduling. This is
    neither per-callback deadline evidence nor target-device CPU utilization.
    Do not run concurrent workloads while collecting a benchmark. A positive
    speedup does not assert output equivalence: check ``stdout_equal`` and use
    an independent functional/audio oracle as well.

    Return every measured wall duration/order, per-variant median, relative
    median speedup (reference/candidate), stdout hashes, compiler/build/run
    provenance. Stdout must be deterministic across all runs of each build;
    otherwise raise ValueError. Nonzero exits raise CalledProcessError, and
    timeout is seconds per compilation or process. Repetitions must be >=3,
    warmups >=0, timeout positive. Scratch binaries/outputs are always removed;
    caller source and include trees are never modified. No persistent audio.
    """
    import hashlib
    import statistics
    import subprocess
    import time
    from .workspace import audio_workspace
    from .provenance import sha256
    if (not isinstance(repetitions, int) or isinstance(repetitions, bool) or repetitions < 3
            or not isinstance(warmups, int) or isinstance(warmups, bool) or warmups < 0
            or not isinstance(timeout, (int, float)) or not 0 < timeout < float('inf')):
        raise ValueError('repetitions >= 3, warmups >= 0 and finite positive timeout required')
    source = Path(source).resolve(strict=True)
    flags, arguments = list(map(str, flags)), list(map(str, arguments))
    candidate_flags = flags if candidate_flags is None else list(map(str,candidate_flags))
    version = subprocess.run([str(compiler), '--version'], check=True, capture_output=True,
                             text=True, timeout=timeout).stdout.splitlines()[0]
    records, runs = [], []
    with audio_workspace() as scratch:
        binaries = []
        for label, includes, variant_flags in [('reference', reference_includes, flags), ('candidate', candidate_includes, candidate_flags)]:
            binary = scratch / label
            command = [str(compiler), *variant_flags, *['-I' + str(Path(p).resolve()) for p in includes],
                       str(source), '-o', str(binary)]
            built = subprocess.run(command, check=True, capture_output=True, text=True, timeout=timeout)
            binaries.append(binary)
            records.append({'variant': label, 'build_argv': command,
                            'build_diagnostics': built.stderr, 'wall_seconds': [], 'stdout_sha256': None})

        def run(index):
            start = time.perf_counter()
            result = subprocess.run([str(binaries[index]), *arguments], check=True,
                                    cwd=scratch, capture_output=True, timeout=timeout)
            elapsed = time.perf_counter() - start
            digest = hashlib.sha256(result.stdout).hexdigest()
            previous = records[index]['stdout_sha256']
            if previous is not None and previous != digest:
                raise ValueError('workload stdout is nondeterministic: ' + records[index]['variant'])
            records[index]['stdout_sha256'] = digest
            return elapsed

        for _ in range(warmups):
            run(0)
            run(1)
        for pair in range(repetitions):
            order = [0, 1] if pair % 2 == 0 else [1, 0]
            for index in order:
                elapsed = run(index)
                records[index]['wall_seconds'].append(elapsed)
                runs.append({'pair': pair, 'variant': records[index]['variant'], 'wall_seconds': elapsed})
        for record in records:
            record['median_wall_seconds'] = statistics.median(record['wall_seconds'])
    return {'compiler': version, 'source_sha256': sha256(source), 'arguments': arguments,
            'warmups_per_variant': warmups, 'repetitions': repetitions,
            'timing_scope': 'process wall time including startup, serial alternating pairs',
            'stdout_equal': records[0]['stdout_sha256'] == records[1]['stdout_sha256'],
            'speedup': records[0]['median_wall_seconds'] / records[1]['median_wall_seconds'],
            'variants': records, 'runs': runs}
