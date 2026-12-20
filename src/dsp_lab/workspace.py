#!/usr/bin/env python3
"""Run one test in an owned temporary directory, removed on success or failure."""
import argparse
from contextlib import contextmanager
import os
from pathlib import Path
import signal
import subprocess
import tempfile
import threading


@contextmanager
def audio_workspace():
    """Keep a single case's generated media out of the repository and reports."""
    main_thread = threading.current_thread() is threading.main_thread()
    previous = signal.getsignal(signal.SIGTERM) if main_thread else None
    def terminated(signum, frame):
        raise SystemExit(128 + signum)
    if main_thread:
        signal.signal(signal.SIGTERM, terminated)
    try:
        with tempfile.TemporaryDirectory(prefix='plugin-audio-test-') as folder:
            yield Path(folder).resolve()
    finally:
        if main_thread:
            signal.signal(signal.SIGTERM, previous)


def run_case(command, **kwargs):
    """Use absolute input/executable paths; {audio_dir} names scratch outputs."""
    with audio_workspace() as folder:
        command = [str(Path(arg).resolve()) if isinstance(arg, os.PathLike) else str(arg)
                   for arg in command]
        command = [arg.replace('{audio_dir}', str(folder)) for arg in command]
        env = dict(kwargs.pop('env', os.environ))
        env.update({name: str(folder) for name in ('TMPDIR', 'TMP', 'TEMP', 'TEST_AUDIO_DIR')})
        return subprocess.run(command, cwd=folder, env=env, **kwargs)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', nargs=argparse.REMAINDER,
                        help='-- /absolute/test [arguments]; use {audio_dir} for outputs')
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ['--'] else args.command
    if not command:
        parser.error('a test command is required')
    code = run_case(command).returncode
    raise SystemExit(code if code >= 0 else 128 - code)


if __name__ == '__main__':
    main()
