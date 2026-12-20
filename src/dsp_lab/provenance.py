"""Streaming hashes and atomically replaced JSON reports."""
from importlib import metadata
import hashlib
import json
import os
from pathlib import Path
import tempfile
from . import __version__


def sha256(path):
    """Hash file bytes in bounded chunks so large captures do not need to fit in RAM."""
    digest = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def bundle_hashes(path):
    """Hash one existing file or every regular file of a directory bundle.

    Returns ``{relative_posix_path: sha256}`` for a directory, or
    ``{filename: sha256}`` for a single file. Paths and contents are explicit;
    no plugin is loaded. Missing paths and empty directories are rejected.
    Symbolic-link files are hashed by their target bytes, like :func:`sha256`.
    """
    path = Path(path).resolve(strict=True)
    files = sorted(p for p in path.rglob('*') if p.is_file()) if path.is_dir() else [path]
    if not files or any(not p.is_file() for p in files):
        raise ValueError('Expected a nonempty bundle directory or regular file')
    return {(p.relative_to(path).as_posix() if path.is_dir() else p.name): sha256(p)
            for p in files}


def toolchain():
    """Identify the package and, when pip recorded it, its source commit.

    Direct Git installs carry a commit in direct_url.json. Ordinary wheel
    installs may only identify the version; editable installs are marked so
    mutable development code is distinguishable in capture evidence.
    """
    result = {'package': 'freqheads-dsp-lab', 'version': __version__}
    try:
        direct = metadata.distribution('freqheads-dsp-lab').read_text('direct_url.json')
        source = json.loads(direct) if direct else {}
        if source.get('vcs_info', {}).get('commit_id'):
            result['source_commit'] = source['vcs_info']['commit_id']
        if source.get('dir_info', {}).get('editable'):
            result['editable_install'] = True
    except metadata.PackageNotFoundError:
        result['installed_distribution'] = False
    return result


def write_json(path, value):
    """Write finite JSON, then atomically replace the report without exposing partial bytes."""
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    # Serialize before creating a file; invalid values must leave no partial report.
    data = json.dumps(value, indent=2, allow_nan=False) + '\n'
    descriptor, temporary = tempfile.mkstemp(prefix=path.name + '.', suffix='.tmp', dir=path.parent)
    try:
        with os.fdopen(descriptor, 'w') as output:
            output.write(data)
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)
