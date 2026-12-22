"""Generate/build or serially measure optional external Faust kernels.

This runnable example uses DSP Lab's existing timing API; it owns only this
study's workloads and exactness gate. No downloads, installs or plugin edits.
Generated files/binaries remain in an explicit fresh output directory.
"""
import argparse
import json
from pathlib import Path
import platform
import subprocess
from dsp_lab.benchmark import paired_order, summarize_pairs
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256 as digest, write_json

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
WORKLOADS = ('smoothing', 'biquad', 'envelope')


def run(argv):
    """Run an explicit argument vector, propagating failure without retries."""
    return subprocess.check_output([str(a) for a in argv], text=True, timeout=180)



def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('build', 'measure'))
    parser.add_argument('--faust-root', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--cxx', default='clang++')
    parser.add_argument('--pairs', type=int, default=8)
    args = parser.parse_args()
    paired_order(args.pairs)  # Validate before starting any subprocess.
    output = args.output.resolve()
    faust_root = args.faust_root.resolve()
    if args.action == 'build':
        output.mkdir(parents=True, exist_ok=False)
        faust = faust_root/'build/bin/faust'
        metadata = {'baseline_commit': run(['git', '-C', ROOT, 'rev-parse', 'HEAD']).strip(),
                    'faust_version': run([faust, '--version']),
                    'compiler_version': run([args.cxx, '--version']),
                    'platform': platform.platform(), 'machine': platform.machine(),
                    'faust_sha256': digest(faust), 'commands': [], 'sha256': {}}
        flags = ['-std=c++17', '-O2', '-fno-fast-math', '-ffp-contract=on']
        if platform.system() == 'Darwin':
            flags += ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
        for index, workload in enumerate(WORKLOADS):
            for mode in ('scalar', 'vector'):
                folder = output/(workload+'-'+mode)
                folder.mkdir()
                commands = [[faust, '-I', faust_root/'libraries', '-lang', 'cpp', '-single',
                             '-cn', 'Generated', *(['-vec', '-vs', '32'] if mode == 'vector' else []),
                             HERE/(workload+'.dsp'), '-o', folder/'generated.hpp'],
                            [args.cxx, *flags, '-DWORKLOAD='+str(index), '-I', folder,
                             '-I', faust_root/'architecture', '-I', get_include(),
                             HERE/'probe.cpp', '-o', folder/'probe']]
                for command in commands:
                    run(command)
                    metadata['commands'].append([str(a) for a in command])
                for path in (folder/'generated.hpp', folder/'probe', HERE/(workload+'.dsp')):
                    metadata['sha256'][str(path)] = digest(path)
        metadata['sha256'][str(HERE/'probe.cpp')] = digest(HERE/'probe.cpp')
        metadata['sha256'][str(Path(__file__).resolve())] = digest(Path(__file__).resolve())
        write_json(output/'build.json', metadata)
    else:
        # Refuse to replace evidence. Build first, then arrange a quiet window.
        report_path = output/'results.json'
        if report_path.exists():
            raise FileExistsError(report_path)
        report = {'build': json.loads((output/'build.json').read_text()), 'results': []}
        for workload in WORKLOADS:
            for mode in ('scalar', 'vector'):
                binary = output/(workload+'-'+mode)/'probe'
                if digest(binary) != report['build']['sha256'][str(binary)]:
                    raise ValueError('Binary differs from build manifest')
                for block in (1, 37, 128, 511):
                    pairs = []
                    for order in paired_order(args.pairs):
                        pair = {'order': list(order)}
                        for label in order:
                            pair[label] = json.loads(run([binary, 'native' if label == 'reference' else 'faust', block]))
                        pairs.append(pair)
                    summary = summarize_pairs(pairs)
                    exact = all(p[label]['mismatched_samples'] == 0 and p[label]['finite']
                                for p in pairs for label in ('reference', 'candidate'))
                    report['results'].append(dict(workload=workload, mode=mode, block=block,
                                                  exact=exact, timing=summary))
                    # Persist progress so failures cannot silently discard earlier cases.
                    write_json(report_path, report)
                    print(workload, mode, block, 'exact', exact, 'CPU reduction %',
                          summary['statistics']['cpu']['reduction_percent']['median'], flush=True)


if __name__ == '__main__':
    main()
