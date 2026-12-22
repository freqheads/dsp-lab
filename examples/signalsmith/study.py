"""Optional pinned Signalsmith FFT study using DSP Lab paired benchmark APIs.

Dependencies are explicit external source directories, never downloaded here.
Build and measure are separate so compiler load stays out of timing runs.
"""
import argparse
import json
from pathlib import Path
import platform
import subprocess
from dsp_lab.benchmark import paired_order, summarize_pairs
from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256 as sha, write_json
ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
PINS = {'signalsmith-dsp': 'ca390d28c41ea5108a528e2e81faa4088f2f8ac8',
        'signalsmith-linear': '7bb1c8f36794d6980080ce817c91f8da8fe56a66'}


def run(command):
    return subprocess.check_output([str(a) for a in command], text=True, timeout=180)



def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('build', 'measure'))
    parser.add_argument('--dependencies', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--pairs', type=int, default=8)
    args = parser.parse_args()
    paired_order(args.pairs)  # Validate before starting any subprocess.
    deps, output = args.dependencies.resolve(), args.output.resolve()
    names = ['classic', 'linear'] + (['accelerate'] if platform.system() == 'Darwin' else [])
    if args.action == 'build':
        for name, pin in PINS.items():
            if run(['git', '-C', deps/name, 'rev-parse', 'HEAD']).strip() != pin:
                raise ValueError('Dependency revision mismatch: '+name)
            if run(['git', '-C', deps/name, 'status', '--porcelain']):
                raise ValueError('Dependency is dirty: '+name)
        output.mkdir(parents=True, exist_ok=False)
        manifest = {'pins': PINS, 'platform': platform.platform(), 'machine': platform.machine(),
                    'baseline': run(['git', '-C', ROOT, 'rev-parse', 'HEAD']).strip(),
                    'compiler': run(['clang++', '--version']), 'commands': [], 'sha256': {}}
        for name in names:
            command = ['clang++', '-std=c++17', '-O2', '-fno-fast-math', '-ffp-contract=on',
                       '-I', deps, '-I', get_include(), HERE/'probe.cpp', '-o', output/name]
            if platform.system() == 'Darwin':
                command += ['-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1']
            if name == 'classic':
                command += ['-DCLASSIC']
            if name == 'accelerate':
                command += ['-DSIGNALSMITH_USE_ACCELERATE', '-framework', 'Accelerate']
            run(command)
            manifest['commands'].append([str(a) for a in command])
            manifest['sha256'][str(output/name)] = sha(output/name)
        manifest['sha256'][str(HERE/'probe.cpp')] = sha(HERE/'probe.cpp')
        manifest['sha256'][str(Path(__file__).resolve())] = sha(Path(__file__).resolve())
        write_json(output/'build.json', manifest)
    else:
        report_path = output/'results.json'
        if report_path.exists():
            raise FileExistsError(report_path)
        report = {'build': json.loads((output/'build.json').read_text()), 'results': []}
        for name in names:
            binary = output/name
            if sha(binary) != report['build']['sha256'][str(binary)]:
                raise ValueError('Binary hash mismatch')
            pairs = []
            for order in paired_order(args.pairs):
                pair = {'order': list(order)}
                for label in order:
                    pair[label] = json.loads(run([binary, 'native' if label == 'reference' else 'candidate']))
                pairs.append(pair)
            summary = summarize_pairs(pairs)
            exact = all(p[k]['mismatched_complex_bins'] == 0 and p[k]['finite']
                        for p in pairs for k in ('reference', 'candidate'))
            report['results'].append({'backend': name, 'exact': exact, 'timing': summary})
            write_json(report_path, report)
            print(name, 'exact', exact, 'CPU reduction %', summary['statistics']['cpu']['reduction_percent']['median'])


if __name__ == '__main__':
    main()
