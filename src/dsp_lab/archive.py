"""Read-only validation before reusing previously captured experiment audio.

This module uses only the standard library. Experiment controls, timing/reset
policy and the decision to reuse a reference remain explicit consumer inputs.
"""
import json
import math
from pathlib import Path

from .provenance import bundle_hashes, sha256


def _same_json(actual, expected):
    # Python considers True == 1; that must not validate a boolean control or
    # manifest policy against a numeric setting.
    if isinstance(actual, bool) or isinstance(expected, bool):
        return type(actual) is type(expected) and actual == expected
    if isinstance(actual, dict) and isinstance(expected, dict):
        return actual.keys() == expected.keys() and all(
            _same_json(actual[k], expected[k]) for k in expected)
    if isinstance(actual, list) and isinstance(expected, list):
        return len(actual) == len(expected) and all(
            _same_json(a, b) for a, b in zip(actual, expected))
    return actual == expected


def _verify_audio_hash(manifest, label, path):
    found = []
    flat = label + '_sha256'
    if flat in manifest:
        found.append(manifest[flat])
    if isinstance(manifest.get(label), dict) and 'sha256' in manifest[label]:
        found.append(manifest[label]['sha256'])
    digest = sha256(path)
    if not found or any(value != digest for value in found):
        raise ValueError('Archive validation rejected: ' + label + ' hash differs or is missing')


def validate_capture_archive(manifest_path, input_path, output_path, *, plugin_path,
                             expected=None, readback=None, numeric_atol=1e-6):
    """Validate immutable capture files and explicit consumer policy before reuse.

    Args:
        manifest_path: Existing finite JSON object with ``status='captured'``,
            ``plugin_sha256`` and input/output hashes. Audio hashes may use
            nested ``input.sha256``/``output.sha256`` (DSP Lab captures) or
            flat ``input_sha256``/``output_sha256`` fields. When both are
            present, both must agree with current bytes.
        input_path: Exact input file whose bytes must match the manifest.
        output_path: Exact retained output file; it is hashed, never rendered.
        plugin_path: Existing reference file/bundle to compare against every
            archived ``plugin_sha256`` entry. No plugin or licensing code loads.
        expected: Optional finite JSON object of top-level manifest fields to
            match exactly, e.g. settings, sample_rate, block_size, reset and
            normalization. Nested objects are compared completely; extra
            top-level manifest fields are preserved. Bool is distinct from int.
        readback: Optional requested scalar control dictionary. Each requested
            bool/string must match its type/value; numeric controls must be
            finite and within ``numeric_atol`` absolute units. Extra archived
            readback controls are permitted.
        numeric_atol: Finite nonnegative tolerance in caller control units.

    Returns:
        Parsed manifest dictionary, unchanged. The helper does not copy files,
        rewrite provenance, choose timing policy or assert sonic equivalence.

    Raises:
        ValueError: Malformed/nonfinite metadata, missing required identity,
            mismatched bytes, policy or controls. Missing/unreadable files raise
            their normal ``OSError`` subclass. All checks are read-only.
    """
    if (isinstance(numeric_atol, bool) or not isinstance(numeric_atol, (int, float))
            or not math.isfinite(numeric_atol) or numeric_atol < 0):
        raise ValueError('Finite nonnegative numeric_atol required')
    for name, value in (('expected', expected), ('readback', readback)):
        if value is not None and not isinstance(value, dict):
            raise ValueError(name + ' must be a JSON object')
        json.dumps(value, allow_nan=False)
    manifest = json.loads(Path(manifest_path).read_text())
    if not isinstance(manifest, dict):
        raise ValueError('Archive manifest must be a JSON object')
    json.dumps(manifest, allow_nan=False)
    if manifest.get('status') != 'captured':
        raise ValueError('Archive validation rejected: capture status is not captured')
    _verify_audio_hash(manifest, 'input', input_path)
    _verify_audio_hash(manifest, 'output', output_path)
    if not _same_json(manifest.get('plugin_sha256'), bundle_hashes(plugin_path)):
        raise ValueError('Archive validation rejected: plugin bundle differs')
    for key, value in (expected or {}).items():
        if key not in manifest or not _same_json(manifest[key], value):
            raise ValueError('Archive validation rejected: ' + key + ' policy differs')
    actual_controls = manifest.get('readback', {})
    if not isinstance(actual_controls, dict):
        raise ValueError('Archive readback must be a JSON object')
    for key, requested in (readback or {}).items():
        actual = actual_controls.get(key)
        if isinstance(requested, bool):
            valid = isinstance(actual, bool) and actual == requested
        elif isinstance(requested, str):
            valid = isinstance(actual, str) and actual == requested
        elif isinstance(requested, (int, float)):
            valid = (not isinstance(actual, bool) and isinstance(actual, (int, float))
                     and math.isfinite(actual) and abs(actual-requested) <= numeric_atol)
        else:
            raise ValueError('Readback expectations must be bool, string or numeric scalars')
        if not valid:
            raise ValueError('Archive validation rejected: ' + key + ' readback differs')
    return manifest
