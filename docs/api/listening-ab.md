# Qualitative local A/B preparation

```python
from dsp_lab.listening import prepare_ab

result = prepare_ab(
    [{'id': 'private-case-01',
      'first': '/absolute/first-capture.wav',
      'second': '/absolute/second-capture.wav',
      'first_sha256': 'EXPECTED_SHA256',
      'second_sha256': 'EXPECTED_SHA256'}],
    '/local/listening/session-01',
    answer_key='/local/private/session-01-key.json', seed=42,
    metadata={'objective': 'Record qualitative observations on unchanged captures'},
)
print(result['index'])
```

Replace the expected hashes with actual capture hashes, or omit them only when
the caller has explicitly performed source validation elsewhere. The helper
always hashes the sources and verifies copied bytes. Opening the returned
`index` locally shows neutral numbered cases with standard A/B audio controls.
Playing either recording pauses the other. Changing cases pauses both. Record
observations separately; the page collects no responses, grading or statistics.
It has no X, trial procedure, external resources, upload or network request code.
Browser/codec support and listening acceptance are separate from preparation.

## API and ownership

`prepare_ab(pairs, output_dir, *, answer_key, seed, metadata=None)` accepts a
nonempty sequence of dictionaries using the existing `first`/`second` pair
convention. Each pair has a distinct nonempty string `id` and two existing WAV
paths. Optional `first_sha256`/`second_sha256` strings must match source bytes.
An optional string `label` is private; it is never a participant-facing label.
Paths are resolved absolutely. No decoding, trimming, alignment, normalization,
conversion, rendering or plugin loading occurs. PCM16 and Float32 WAVs, for
example, retain their entire original bytes and timing.

`seed` must be an explicit integer, excluding booleans. With the same ordered
pairs and seed, case order, one blinded A/B assignment per case and opaque asset
names are reproducible. This is qualitative random assignment, with no promise
of counterbalance or independent repeated trials. Each unique source SHA-256 is
copied once; repeated content reuses its opaque asset path. Two pairs containing
four distinct recordings create exactly four assets, regardless of how often
the listener replays them. Deduplication can reveal that cases share a recording;
do not reuse captures when that cue conflicts with the consumer's protocol.

The output directory and private key path must both be new. The key must resolve
outside the public session directory, including through parent symlinks. It is
written with mode `0600`; `metadata`, when supplied, must be a finite JSON
dictionary and stays in that key. The key retains source paths/hashes, pair ids,
optional labels, seed and A/B assignments. Keep it and the source recordings
away from participants. The helper starts no browser, server or other process.

The returned dictionary contains absolute `index`, `session` and `answer_key`
paths, plus `case_count`, `asset_count` and `session_id`. The public
`dsp-lab-ab-session-v1` manifest has `session_id` and `cases`; each case has a
neutral `C0001`-style id, `Case 1`-style label and an `audio` mapping with A/B
relative paths. It contains no seed, original filenames, hashes, pair ids,
private labels, metadata or processor mapping. The private `dsp-lab-ab-key-v1`
manifest records the same session id, `seed`, source `pairs`, assignment `cases`,
`metadata` and the unchanged-byte policy. A session id identifies public order
and opaque paths; it does not authenticate audio.

Bad arguments or identity/copy mismatches raise `ValueError`; existing output or
key paths raise `FileExistsError`; missing/unreadable files raise `OSError`.
Source validation occurs before output creation. A later failure leaves the
new output with a generic `failure.json` containing only status/error type,
without private path/error text. Original captures remain untouched. The caller
owns successful and failed session cleanup; use [DSP Lab workspaces](../USAGE.md)
for disposable cases.

## Example and limits

The function needs only the base package, with no NumPy, host or browser-tool
extra. Run the complete synthetic example from a source checkout:

```sh
python examples/listening_ab.py --output /local/listening/demo \
  --answer-key /local/private/demo-key.json
```

It generates four basic tone fixtures in an owned temporary workspace, copies
them into a two-case/four-asset session and removes the temporary originals.
The caller owns the returned session/key. To regenerate, select new paths.

Use an independent facilitator for blinding. Source access, a known seed,
developer tools, file sizes, waveform/level/latency cues or content reuse can
reveal assignments. This is cooperative experimental blinding. These recordings
retain raw levels, startup, latency and tails. Preparation, a listener's
preference and a formal discrimination/equivalence claim are separate results.
Do not upload private or licensed captures without the appropriate permission.

The existing [`prepare_abx`](../LISTENING.md) API and page retain their original
counterbalanced trial/response behavior; selecting this optional helper changes
neither those defaults nor any consumer dependency automatically.
