"""Completed plain-tar validation and exclusively owned selected extraction."""
from pathlib import Path, PurePosixPath
import shutil
import tarfile

from .provenance import sha256


def _parts(value):
    if not isinstance(value, str):
        raise ValueError('Archive name must be a string')
    parts = value.split('/')
    if (PurePosixPath(value).is_absolute() or '\\' in value or '\x00' in value
            or any(part in ('', '.', '..') for part in parts)):
        raise ValueError('Unsafe archive path')
    return tuple(parts)


def inspect_plain_tar(path, *, max_regular_bytes, prefix=(), allowed_members=None,
                      select_extensions=None, expected_regular_bytes=None,
                      expected_regular_files=None, case_sensitive=False,
                      destination=None):
    """Validate every plain-tar member, optionally extracting selected files.

    Args:
        path: Existing uncompressed tar, opened read-only. No network access.
        max_regular_bytes: Positive integer bound on all regular-file bytes.
        prefix: Explicit tuple of POSIX directory components required on every
            member; removed from extracted names. Default imposes no prefix.
        allowed_members: Optional iterable of exact full member names; any
            unlisted member (including a directory) rejects the archive.
        select_extensions: Optional iterable of lowercase/dotted suffixes,
            matched case-insensitively. None selects every regular file.
        expected_regular_bytes: Optional exact total bytes before extraction.
        expected_regular_files: Optional exact regular-file count.
        case_sensitive: False also rejects casefold-colliding member names.
        destination: Optional NEW directory for selected files. Existing targets
            and symlink ancestors reject; only a directory created by this call
            is removed on extraction failure. Parent must already exist.

    Returns:
        Dictionary with regular_bytes, regular_files, selected_files and members
        (name, relative_path, bytes, selected, and extracted sha256 if requested).
        Directories are validated but omitted from members. Order is tar order.
        Input archive and unselected contents remain unchanged.

    Raises:
        ValueError for unsafe names, duplicate/colliding paths, links/specials/
        sparse members, bound/count mismatch, missing 1024-byte zero terminator,
        invalid framing or truncated contents. OSError/tarfile errors propagate.
        The complete archive is validated before destination creation. Extraction
        uses exclusive file creation and bounded streaming; no extractall call.
        This is a local trusted-parent API, not a concurrent filesystem attacker
        sandbox. Call paths.local_path separately when locality is required.
        Memory is proportional to member metadata, not file contents.
    """
    if (isinstance(max_regular_bytes, bool) or not isinstance(max_regular_bytes, int)
            or max_regular_bytes <= 0):
        raise ValueError('max_regular_bytes must be a positive integer')
    for value in (expected_regular_bytes, expected_regular_files):
        if value is not None and (isinstance(value, bool) or not isinstance(value, int) or value < 0):
            raise ValueError('Expected counts must be nonnegative integers')
    prefix = tuple(prefix)
    if prefix and _parts('/'.join(prefix)) != prefix:
        raise ValueError('Invalid archive prefix')
    allowed = None if allowed_members is None else set(allowed_members)
    extensions = None if select_extensions is None else {s.lower() for s in select_extensions}
    target = None if destination is None else Path(destination)
    if target is not None:
        if '..' in target.parts:
            raise ValueError('Unsafe extraction target')
        for component in (target, *target.parents):
            if component.is_symlink():
                raise ValueError('Symlink extraction target')
        if target.exists():
            raise ValueError('Extraction target must be new')
        if not target.parent.is_dir():
            raise ValueError('Extraction parent must exist')
    records, selected, seen, folded = [], [], set(), set()
    total = 0
    owned = False
    with Path(path).open('rb') as stream:
        stream.seek(0, 2)
        size = stream.tell()
        if size < 1024 or size % 512:
            raise ValueError('Incomplete tar block framing')
        stream.seek(-1024, 2)
        if stream.read() != b'\0' * 1024:
            raise ValueError('Missing complete tar end marker')
        stream.seek(0)
        with tarfile.open(fileobj=stream, mode='r:') as bundle:
            logical_end = 0
            for member in bundle.getmembers():
                logical_end = max(logical_end, member.offset_data + ((member.size + 511) // 512) * 512)
                name = member.name.rstrip('/') if member.isdir() else member.name
                parts = _parts(name)
                if parts[:len(prefix)] != prefix:
                    raise ValueError('Archive path outside required prefix')
                if allowed is not None and name not in allowed:
                    raise ValueError('Archive member outside allowed set')
                if name in seen or (not case_sensitive and name.casefold() in folded):
                    raise ValueError('Duplicate or case-colliding archive path')
                seen.add(name)
                folded.add(name.casefold())
                if member.isdir():
                    continue
                if (not member.isreg() or member.issparse() or member.size < 0
                        or len(parts) <= len(prefix)):
                    raise ValueError('Archive contains a link, special or sparse file')
                if member.offset_data + ((member.size + 511) // 512) * 512 > size - 1024:
                    raise ValueError('Truncated archive member')
                total += member.size
                if total > max_regular_bytes:
                    raise ValueError('Archive regular bytes exceed bound')
                relative = PurePosixPath(*parts[len(prefix):])
                choose = extensions is None or relative.suffix.lower() in extensions
                row = dict(name=name, relative_path=relative.as_posix(), bytes=member.size, selected=choose)
                records.append(row)
                if choose:
                    selected.append((member, relative, row))
            # tarfile stops at its first end marker. Reject hidden concatenated
            # archives/nonzero trailing blocks rather than silently ignoring them.
            stream.seek(logical_end)
            while True:
                tail = stream.read(1024 * 1024)
                if not tail:
                    break
                if any(tail):
                    raise ValueError('Nonzero data after tar end marker')
            if expected_regular_bytes is not None and total != expected_regular_bytes:
                raise ValueError('Archive regular byte count differs')
            if expected_regular_files is not None and len(records) != expected_regular_files:
                raise ValueError('Archive regular file count differs')
            try:
                if target is not None:
                    target.mkdir()
                    owned = True
                    for member, relative, row in selected:
                        output = target.joinpath(*relative.parts)
                        output.parent.mkdir(parents=True, exist_ok=True)
                        source = bundle.extractfile(member)
                        if source is None:
                            raise ValueError('Cannot read regular archive member')
                        with source, output.open('xb') as result:
                            shutil.copyfileobj(source, result, length=1024 * 1024)
                        if output.stat().st_size != member.size:
                            raise ValueError('Extracted member is incomplete')
                        row['sha256'] = sha256(output)
            except BaseException:
                if owned:
                    shutil.rmtree(target)
                raise
    return dict(regular_bytes=total, regular_files=len(records),
                selected_files=len(selected), members=records)
