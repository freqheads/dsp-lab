# Archived capture validation

`dsp_lab.archive.validate_capture_archive` verifies existing capture bytes and
consumer-supplied experiment policy before a reference is reused. It loads no
plugin, copies no files and leaves the historical manifest unchanged. This API
and `dsp_lab.provenance.bundle_hashes` use only Python's standard library.

```python
from dsp_lab.archive import validate_capture_archive

manifest = validate_capture_archive(
    'previous/reference/manifest.json', 'inputs/probe.wav',
    'previous/reference/output.wav', plugin_path='/installed/Reference.vst3',
    expected={
        'sample_rate': 48000, 'block_size': 128,
        'reset': False, 'host_latency_compensation': False,
        'normalization': 'none', 'settings': {'amount': 3.0},
    },
    readback={'amount': 3.0}, numeric_atol=0.01,
)
```

The caller owns control names/units, reset conventions, input preparation,
latency policy and the choice of fields to require. Include all policy that
defines the experiment in `expected`; the helper cannot infer omitted policy.
The example's boolean reset matches DSP Lab `capture_effect` manifests; a
consumer whose historical reset field is a string must require that exact
string instead. Nested settings compare completely, not as a subset.

Required identity is `status='captured'`, the current complete plugin bundle
hash mapping, and both audio hashes. Audio fields may be nested
`input.sha256`/`output.sha256` or legacy flat
`input_sha256`/`output_sha256`. If both representations exist, every value must
match current bytes. Added/removed/changed bundle files fail validation.

Readback bools and strings require exact type/value. Numeric readbacks use a
finite absolute tolerance in the control's physical units; booleans cannot
masquerade as numeric values. All metadata must be finite JSON. The function
returns the parsed original manifest dictionary or raises `ValueError` on a
mismatch; missing/unreadable files retain normal `OSError` subclasses. No output
directory is created or changed, including on failure.

`bundle_hashes(path)` returns SHA-256 values keyed by POSIX relative filenames
for a nonempty directory, or by filename for a single file. Like `sha256`, it
hashes symbolic-link file targets by their content. It raises for absent paths
or empty directories. These hashes establish current byte identity, not code
authenticity or an immutable external trust anchor.

Reused references should retain their original manifests and source revision.
Record the original manifest hash, its location and the new candidate's identity
in the new run. Validation does not establish perceptual or numerical parity.
