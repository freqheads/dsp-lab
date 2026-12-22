"""Bounded, read-only collection of runtime-profile JSON from exported ZIPs."""
import hashlib
import json
import math
from pathlib import PurePosixPath
import stat
import zipfile
from .provenance import sha256


def _unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError('Duplicate JSON key: ' + key)
        result[key] = value
    return result


def _finite(value):
    if isinstance(value, float) and not math.isfinite(value):
        raise ValueError('Nonfinite profile value')
    if isinstance(value, dict):
        for child in value.values():
            _finite(child)
    elif isinstance(value, list):
        for child in value:
            _finite(child)


def read_profile_zip(path, *, prefix, max_files=256, max_file_bytes=2*1024*1024,
                     max_total_bytes=32*1024*1024):
    """Read selected schema-1 runtime-profile reports without extracting files.

    ``prefix`` is an explicit relative POSIX directory in the caller's export.
    Only its direct ``*.json`` members are read. Paths, symlinks, duplicate names,
    duplicate JSON keys, nonfinite numbers and invalid report envelopes fail.
    Bounds are positive integers; compressed streams are read with a byte cap.
    Empty selections fail. Returns source/member SHA-256 hashes and unmodified
    parsed reports; no averaging or timing/overhead correction is applied.
    Caller owns the ZIP and chooses where a resulting report is written.
    """
    if not isinstance(prefix, str) or not prefix or '\\' in prefix:
        raise ValueError('An explicit POSIX profile directory is required')
    root = PurePosixPath(prefix)
    if root.is_absolute() or any(p in ('', '.', '..') for p in prefix.rstrip('/').split('/')):
        raise ValueError('Unsafe profile prefix')
    selected_prefix = root.as_posix() + '/'
    for bound in (max_files, max_file_bytes, max_total_bytes):
        if type(bound) is not int or bound <= 0:
            raise ValueError('Profile bounds must be positive integers')
    records, total, names = [], 0, set()
    with zipfile.ZipFile(path) as archive:
        for member in archive.infolist():
            name = member.filename
            if not name.startswith(selected_prefix) or member.is_dir():
                continue
            tail = name[len(selected_prefix):]
            if '\\' in tail or '/' in tail or tail in ('.', '..'):
                raise ValueError('Unsafe or nested profile member')
            if not tail.endswith('.json'):
                continue
            if name in names or stat.S_ISLNK(member.external_attr >> 16):
                raise ValueError('Duplicate member or symlink')
            names.add(name)
            if len(names) > max_files or member.file_size > max_file_bytes:
                raise ValueError('Profile file/count bound exceeded')
            with archive.open(member) as stream:
                raw = stream.read(max_file_bytes + 1)
            total += len(raw)
            if len(raw) > max_file_bytes or total > max_total_bytes:
                raise ValueError('Profile byte bound exceeded')
            try:
                report = json.loads(raw, object_pairs_hook=_unique_object,
                                    parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))
                _finite(report)
            except (UnicodeError, RecursionError, json.JSONDecodeError) as error:
                raise ValueError('Invalid profile JSON') from error
            if (not isinstance(report, dict) or type(report.get('schema')) is not int or
                    report['schema'] != 1 or report.get('kind') not in ('window', 'summary') or
                    not isinstance(report.get('session_id'), str) or not report['session_id'] or
                    not isinstance(report.get('build_tag'), str) or
                    not isinstance(report.get('rows'), list)):
                raise ValueError('Invalid runtime-profile envelope')
            records.append({'member': name, 'sha256': hashlib.sha256(raw).hexdigest(),
                            'bytes': len(raw), 'report': report})
    if not records:
        raise ValueError('No selected runtime-profile reports')
    return {'schema': 1, 'source_zip_sha256': sha256(path), 'prefix': selected_prefix,
            'selected_bytes': total, 'reports': sorted(records, key=lambda item: item['member']),
            'timing_adjustments': 'none; raw reports retained; nested roles must not be summed'}
