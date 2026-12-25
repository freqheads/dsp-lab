"""Streaming hashes and atomically replaced JSON reports."""
from importlib import metadata
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
from types import MappingProxyType
from . import __version__


def sha256(path):
    """Hash file bytes in bounded chunks so large captures do not need to fit in RAM."""
    digest = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


class ArtifactSnapshot:
    """Reuse captured file identities and JSON within one explicit operation.

    Create a new instance for every validation operation, close it before the
    next child/process operation, and serialize its use. This is a read-only,
    operation-local captured view, not an atomic filesystem snapshot or live
    proof against concurrent writers. Qualified input files must stay quiescent
    throughout the operation. There is no global, persistent or cross-instance
    cache; directories and directory membership are not cached.

    Paths resolve strictly. Each first collection really hashes file content;
    binary content is streamed in 1 MiB chunks and is not retained. JSON-first
    calls parse those same hashed bytes. Hash-first then JSON must reread and
    rehash the file and match the prior digest/version before parsing. JSON
    decoding matches Path.read_text()/json.loads, including default encoding,
    universal newlines and errors. Returned identities and JSON are fresh
    ordinary dict/list/scalar copies; internal parsed data is immutable.
    Container conversion uses explicit stacks rather than Python calls per
    nesting level; the JSON decoder retains its own ordinary nesting limits.

    Descriptor/path identity and size/mtime/ctime checks reject normal mutation
    or replacement during collection and on reuse; access time is excluded.
    Metadata never substitutes for the first content hash. Missing/unreadable
    files and malformed JSON retain their normal exceptions. An inconsistent
    version raises ValueError. Any failed request poisons the instance without
    retry; later requests raise RuntimeError. close() drops owned memory and
    is idempotent; use after close also raises RuntimeError. No caller file,
    clock, process or environment is changed. No optional dependency is used.
    """
    def __init__(self):
        self._files = {}
        self._aliases = {}
        self._closed = False
        self._failed = False

    def __enter__(self):
        self._active()
        return self

    def __exit__(self, kind, error, traceback):
        self.close()
        return False

    def close(self):
        """Discard all owned file/JSON records; existing caller copies survive."""
        self._files.clear()
        self._aliases.clear()
        self._closed = True

    def sha256(self, path):
        """Return the operation's streamed SHA256 digest for a strict file path."""
        _, entry = self._get(path, False)
        return entry[1]

    def identity(self, path):
        """Return a fresh {'path': canonical absolute path, 'sha256': digest}."""
        canonical, entry = self._get(path, False)
        return {'path': str(canonical), 'sha256': entry[1]}

    def read_json(self, path):
        """Return fresh ordinary JSON data parsed from this operation's hashed bytes."""
        _, entry = self._get(path, True)
        try:
            return self._thaw(entry[2])
        except BaseException:
            self._files.clear()
            self._aliases.clear()
            self._failed = True
            raise

    def _active(self):
        if self._closed or self._failed:
            raise RuntimeError('ArtifactSnapshot is closed or failed; create a new operation')

    @staticmethod
    def _version(status):
        return (status.st_dev, status.st_ino, status.st_mode, status.st_size,
                status.st_mtime_ns, status.st_ctime_ns)

    @staticmethod
    def _changed(path):
        raise ValueError('Artifact changed during operation: ' + str(path))

    def _path_current(self, requested, canonical, version):
        if requested.resolve(strict=True) != canonical:
            self._changed(requested)
        if self._version(canonical.stat()) != version:
            self._changed(requested)

    def _reuse(self, requested, canonical, entry):
        # Reopen to preserve genuine access checks; no cached bytes are reread.
        with canonical.open('rb') as stream:
            if self._version(os.fstat(stream.fileno())) != entry[0]:
                self._changed(requested)
        self._path_current(requested, canonical, entry[0])

    def _collect(self, requested, canonical, entry, want_json):
        digest = hashlib.sha256()
        chunks = [] if want_json else None
        with canonical.open('rb') as stream:
            before = self._version(os.fstat(stream.fileno()))
            if entry is not None and before != entry[0]:
                self._changed(requested)
            for chunk in iter(lambda: stream.read(1024 * 1024), b''):
                digest.update(chunk)
                if chunks is not None:
                    chunks.append(chunk)
            if self._version(os.fstat(stream.fileno())) != before:
                self._changed(requested)
        self._path_current(requested, canonical, before)
        value = digest.hexdigest()
        if entry is not None and value != entry[1]:
            self._changed(requested)
        if not want_json:
            return (before, value)
        with io.TextIOWrapper(io.BytesIO(b''.join(chunks)), encoding=None, newline=None) as text:
            parsed = json.loads(text.read())
        frozen = self._freeze(parsed)
        self._path_current(requested, canonical, before)
        return (before, value, frozen)

    def _get(self, path, want_json):
        self._active()
        try:
            requested = Path(path).absolute()
            canonical = requested.resolve(strict=True)
            previous = self._aliases.get(requested)
            if previous is not None and previous != canonical:
                self._changed(requested)
            entry = self._files.get(canonical)
            if entry is None or (want_json and len(entry) == 2):
                entry = self._collect(requested, canonical, entry, want_json)
                self._files[canonical] = entry
            else:
                self._reuse(requested, canonical, entry)
            self._aliases[requested] = canonical
            return canonical, entry
        except BaseException:
            self._files.clear()
            self._aliases.clear()
            self._failed = True
            raise

    @classmethod
    def _freeze(cls, value):
        containers = (dict, list)
        if not isinstance(value, containers):
            return value
        completed = {}
        pending = [(value, False)]
        while pending:
            node, expanded = pending.pop()
            if not expanded:
                pending.append((node, True))
                children = node.values() if isinstance(node, dict) else node
                pending.extend((item, False) for item in children if isinstance(item, containers))
            elif isinstance(node, dict):
                completed[id(node)] = MappingProxyType({
                    key: completed[id(item)] if isinstance(item, containers) else item
                    for key, item in node.items()})
            else:
                completed[id(node)] = tuple(
                    completed[id(item)] if isinstance(item, containers) else item for item in node)
        return completed[id(value)]

    @classmethod
    def _thaw(cls, value):
        if not isinstance(value, (MappingProxyType, tuple)):
            return value
        result = {} if isinstance(value, MappingProxyType) else []
        pending = [(value, result)]
        while pending:
            node, target = pending.pop()
            items = node.items() if isinstance(node, MappingProxyType) else enumerate(node)
            for key, item in items:
                if isinstance(item, MappingProxyType):
                    copied = {}
                    pending.append((item, copied))
                elif isinstance(item, tuple):
                    copied = []
                    pending.append((item, copied))
                else:
                    copied = item
                if isinstance(target, dict):
                    target[key] = copied
                else:
                    target.append(copied)
        return result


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
