#!/usr/bin/env python3
"""Reject audio and dense sample arrays in the Git index; no third-party packages."""
import argparse
from pathlib import Path
import subprocess

EXTENSIONS = {'.wav', '.wave', '.aif', '.aiff', '.aifc', '.flac', '.mp3', '.m4a',
              '.ogg', '.opus', '.aac', '.caf', '.pcm', '.raw', '.f32', '.f64', '.npy', '.npz'}


def audio_header(head):
    """Recognize supported audio/array signatures even when the filename is misleading."""
    return (head[:4] in (b'fLaC', b'OggS', b'caff') or head[:3] == b'ID3'
            or head.startswith(b'\x93NUMPY')
            or head[:4] in (b'RIFF', b'RF64', b'RIFX') and head[8:12] == b'WAVE'
            or head[:4] == b'FORM' and head[8:12] in (b'AIFF', b'AIFC'))


def violations(repo):
    """Return indexed paths containing audio/sample arrays, inspecting staged Git blobs."""
    paths = subprocess.check_output(['git', '-C', str(repo), 'ls-files', '--stage', '-z'])
    result = []
    inspect = []
    for entry in paths.split(b'\0'):
        if not entry:
            continue
        metadata, filename = entry.split(b'\t', 1)
        mode, object_id, _stage = metadata.split()
        name = filename.decode('utf-8', errors='surrogateescape')
        path = repo / name
        if path.suffix.lower() in EXTENSIONS:
            result.append(name)
        elif mode in (b'100644', b'100755'):
            inspect.append((name, object_id))
    # Check staged bytes, even if the working file was changed after git add.
    # Drain one blob at a time instead of retaining the repository in memory.
    with subprocess.Popen(['git', '-C', str(repo), 'cat-file', '--batch'],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as git:
        for name, object_id in inspect:
            git.stdin.write(object_id + b'\n')
            git.stdin.flush()
            header = git.stdout.readline().split()
            if len(header) != 3 or header[1] != b'blob':
                raise ValueError('Cannot inspect tracked object: ' + name)
            size = int(header[2])
            head = git.stdout.read(min(12, size))
            remaining = size - len(head)
            while remaining:
                block = git.stdout.read(min(65536, remaining))
                if not block:
                    raise ValueError('Truncated Git object: ' + name)
                remaining -= len(block)
            if git.stdout.read(1) != b'\n':
                raise ValueError('Malformed Git object response')
            if audio_header(head):
                result.append(name)
        git.stdin.close()
        if git.wait():
            raise ValueError('Git object inspection failed')
    return sorted(result)


def main(default_repo=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repo', type=Path, default=Path(default_repo) if default_repo is not None else Path.cwd())
    args = parser.parse_args()
    found = violations(args.repo.resolve())
    if found:
        print('Audio/sample arrays must be generated temporarily, not tracked:\n' + '\n'.join(found))
        raise SystemExit(1)
    print('PASS: no tracked audio or dense sample arrays')


if __name__ == '__main__':
    main()
