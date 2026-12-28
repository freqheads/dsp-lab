"""Read-only lexical path and local-filesystem qualification."""
import os
from pathlib import Path, PurePosixPath
import subprocess
import sys


def local_path(value, *, exists=True, linux_filesystems=(
        'ext2', 'ext3', 'ext4', 'xfs', 'btrfs', 'tmpfs', 'overlay', 'zfs', 'ramfs')):
    """Return an absolute lexical Path on a qualified local filesystem.

    Reject traversal, URI/UNC/backslash spellings and any symlink component,
    including dangling links. With exists=False, qualify the closest existing
    ancestor; this does not require a fresh target. macOS requires a /dev/ df
    device, Linux requires a filesystem in the explicit allowlist. Unknown OS
    or filesystem fails closed. This read-only check does not authorize access
    or defend against concurrent path/mount replacement. ValueError indicates
    rejected input; filesystem/subprocess errors propagate. No audio imports.
    """
    text = os.fspath(value)
    path = Path(text)
    if (not path.is_absolute() or '..' in path.parts or '://' in text
            or '\\' in text or text.startswith('//')):
        raise ValueError('Expected absolute local path without traversal')
    for component in [path, *path.parents]:
        if component.is_symlink():
            raise ValueError(f'Symlink input forbidden: {component}')
    probe = path
    while not probe.exists():
        if exists:
            raise ValueError(f'Missing local input: {path}')
        probe = probe.parent
    if sys.platform == 'darwin':
        rows = subprocess.run(['/bin/df', '-P', str(probe)], check=True,
                              capture_output=True, text=True).stdout.splitlines()
        if not rows or not rows[-1].split() or not rows[-1].split()[0].startswith('/dev/'):
            raise ValueError('Input is not on a local device filesystem')
    elif sys.platform.startswith('linux'):
        mounts = []
        for line in Path('/proc/self/mountinfo').read_text().splitlines():
            left, right = line.split(' - ', 1)
            mount = Path(left.split()[4].replace('\\040', ' '))
            if probe == mount or mount in probe.parents:
                mounts.append((len(mount.parts), right.split()[0]))
        filesystem = max(mounts)[1] if mounts else None
        if filesystem not in linux_filesystems:
            raise ValueError(f'Unqualified local filesystem: {filesystem}')
    else:
        raise ValueError('Local filesystem qualification unavailable')
    return path


def relative_path(root, value, *, exists=True, linux_filesystems=(
        'ext2', 'ext3', 'ext4', 'xfs', 'btrfs', 'tmpfs', 'overlay', 'zfs', 'ramfs')):
    """Qualify a strict POSIX receipt-relative string beneath a local root.

    Empty/dot/traversal components, absolute and backslash names are rejected.
    Root must exist and pass local_path; target uses the supplied exists policy.
    Return Path, with local_path errors and read-only/race limitations.
    """
    root = local_path(root, linux_filesystems=linux_filesystems)
    if not isinstance(value, str):
        raise ValueError('Receipt path must be a string')
    parts = value.split('/')
    if (PurePosixPath(value).is_absolute() or '\\' in value
            or any(part in ('', '.', '..') for part in parts)):
        raise ValueError('Unsafe receipt-relative path')
    return local_path(root.joinpath(*parts), exists=exists,
                      linux_filesystems=linux_filesystems)

