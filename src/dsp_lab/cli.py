"""DSP Lab user commands; optional packages are loaded only when needed."""
import argparse
import json
import subprocess
from pathlib import Path
from . import __version__


def main():
    parser = argparse.ArgumentParser(description='Shared plugin experiment and audio comparison tools')
    parser.add_argument('--version', action='version', version=__version__)
    commands = parser.add_subparsers(dest='command', required=True)
    from .firmware.cli import add_parser as add_firmware_parser
    add_firmware_parser(commands)
    signal = commands.add_parser('signal', help='Generate a parameterized stereo float32 WAV')
    signal.add_argument('kind', choices=['tone', 'noise', 'impulse', 'sweep'])
    signal.add_argument('output', type=Path)
    signal.add_argument('--sample-rate', type=int, default=48000)
    signal.add_argument('--seconds', type=float, default=3.)
    signal.add_argument('--frequency', type=float, default=1000.)
    signal.add_argument('--end-frequency', type=float, default=20000.)
    signal.add_argument('--level-db', type=float, default=-12.)
    signal.add_argument('--seed', type=int, default=42)
    compare = commands.add_parser('compare', help='Compare WAVs without fitted gain or alignment')
    compare.add_argument('reference', type=Path)
    compare.add_argument('candidate', type=Path)
    compare.add_argument('--output', type=Path, required=True)
    compare.add_argument('--offset-frames', type=int, default=0)
    compare.add_argument('--format', choices=['pcm', 'float32'], default='pcm')
    compare.add_argument('--sample-rate', type=int, default=48000, help='Required rate for float32 inputs')
    capture = commands.add_parser('capture-effect', help='Render one float32 stereo probe through an effect')
    capture.add_argument('plugin', type=Path)
    capture.add_argument('input', type=Path)
    capture.add_argument('--output', type=Path, required=True, help='New capture directory')
    capture.add_argument('--settings', type=Path, required=True, help='JSON parameter object')
    capture.add_argument('--plugin-name')
    capture.add_argument('--parameter-atol', type=float, default=1e-6)
    capture.add_argument('--sample-rate', type=int, default=48000)
    capture.add_argument('--block', type=int, default=512)
    capture.add_argument('--no-reset', action='store_true', help='Retain raw host timing without end-of-render latency compensation')
    run = commands.add_parser('run', help='Run a test in temporary audio storage')
    run.add_argument('argv', nargs=argparse.REMAINDER)
    guard = commands.add_parser('check-no-audio', help='Check the Git index for tracked audio')
    guard.add_argument('--repo', type=Path, default=Path.cwd())
    cpp = commands.add_parser('cpp', help='Locate optional C++17 analysis headers and CMake files')
    cpp.add_argument('--include-dir', action='store_true')
    cpp.add_argument('--cmake-dir', action='store_true')
    inspect = commands.add_parser('inspect', help='Record symbols or disassembly from a local executable')
    inspect.add_argument('binary', type=Path)
    inspect.add_argument('--mode', choices=['symbols', 'disassemble'], default='symbols')
    inspect.add_argument('--tool', help='Path to nm or objdump compatible tool')
    inspect.add_argument('--output', required=True, type=Path)
    browser = commands.add_parser('browser-check', help='Check a plugin preview in isolated Chrome/Chromium')
    browser.add_argument('target', help='HTML file, preview directory or HTTP(S) URL')
    browser.add_argument('--checks', type=Path, help='Plugin-owned .mjs check module; omit for generic smoke checks')
    browser.add_argument('--output', type=Path, required=True, help='New report/screenshot directory')
    browser.add_argument('--browser', help='Chrome/Chromium executable')
    browser.add_argument('--node', default='node', help='Node.js 22+ executable')
    browser.add_argument('--viewport', default='1320x850', help='WIDTHxHEIGHT in pixels')
    browser.add_argument('--timeout', type=float, default=120, help='Suite deadline in seconds')
    browser.add_argument('--launch-timeout', type=float, default=15, help='Browser-readiness deadline in seconds')
    args = parser.parse_args()
    try:
        if args.command == 'signal':
            from .signals import generate
            from scipy.io import wavfile
            samples = generate(args.kind, sample_rate=args.sample_rate, seconds=args.seconds,
                               frequency=args.frequency, end_frequency=args.end_frequency,
                               level_db=args.level_db, seed=args.seed)
            args.output.parent.mkdir(parents=True, exist_ok=True)
            wavfile.write(args.output, args.sample_rate, samples)
        elif args.command == 'compare':
            if args.output.resolve() in (args.reference.resolve(), args.candidate.resolve()):
                raise ValueError('Comparison output must not replace an input WAV')
            from .waveform import compare, read_wav
            from .provenance import sha256, toolchain, write_json
            if args.format == 'pcm':
                rate, ref = read_wav(args.reference)
                other, candidate = read_wav(args.candidate)
                if rate != other:
                    raise ValueError('Sample rates differ; resample explicitly')
            else:
                from .audio import read_float32_stereo
                rate = args.sample_rate
                ref = read_float32_stereo(args.reference, rate)
                candidate = read_float32_stereo(args.candidate, rate)
            result = compare(ref, candidate, rate, args.offset_frames)
            result['inputs'] = {role: {'path': str(path), 'sha256': sha256(path)} for role, path in
                                [('reference', args.reference), ('candidate', args.candidate)]}
            result['dsp_lab'] = toolchain()
            write_json(args.output, result)
            print(json.dumps(result, indent=2, allow_nan=False))
        elif args.command == 'capture-effect':
            from .capture import capture_effect
            report = capture_effect(args.plugin, args.input, args.output, json.loads(args.settings.read_text()),
                                    sample_rate=args.sample_rate, block=args.block, reset=not args.no_reset,
                                    plugin_name=args.plugin_name, parameter_atol=args.parameter_atol)
            print(json.dumps(report, indent=2, allow_nan=False))
        elif args.command == 'run':
            from .workspace import run_case
            command = args.argv[1:] if args.argv[:1] == ['--'] else args.argv
            if not command:
                parser.error('Supply -- /absolute/test [arguments]')
            code = run_case(command).returncode
            raise SystemExit(code if code >= 0 else 128 - code)
        elif args.command == 'check-no-audio':
            from .hygiene import violations
            found = violations(args.repo.resolve())
            if found:
                raise ValueError('Tracked audio/sample arrays: ' + ', '.join(found))
            print('PASS: no tracked audio or dense sample arrays')
        elif args.command == 'firmware':
            from .firmware.cli import run as run_firmware
            run_firmware(args)
        elif args.command == 'cpp':
            from .cpp import get_include, cmake_dir
            if args.include_dir == args.cmake_dir:
                raise ValueError('Choose exactly one of --include-dir or --cmake-dir')
            print(get_include() if args.include_dir else cmake_dir())
        elif args.command == 'inspect':
            from .inspection import inspect_binary
            from .provenance import write_json
            write_json(args.output, inspect_binary(args.binary, args.mode, args.tool))
        elif args.command == 'browser-check':
            from .browser import browser_check
            viewport = tuple(int(part) for part in args.viewport.lower().split('x'))
            result = browser_check(args.target, args.output, checks=args.checks, browser=args.browser,
                                   node=args.node, viewport=viewport, timeout=args.timeout, launch_timeout=args.launch_timeout)
            print(json.dumps({'status': result['status'], 'checks': len(result['checks']),
                              'report': str(args.output.resolve()/'report.json')}))
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, str(error) + '\n')
