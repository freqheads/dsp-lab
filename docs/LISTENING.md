# Prepare local blind listening

For a small qualitative comparison, use
[`dsp_lab.listening.prepare_ab`](api/listening-ab.md). It creates neutral cases
with A/B controls and copies each unique unchanged WAV once. Two pairs with
four distinct recordings use four assets. Its key stays outside the public
session, and it collects no answers or statistics. The linked guide includes
the full API and a runnable synthetic example.

## Counterbalanced ABX sessions

`dsp_lab.listening.prepare_abx` creates a local, participant-facing page from
explicit pairs of captured WAVs. It copies the original bytes to opaque filenames;
it never aligns, resamples, normalizes, trims or renders audio. Selecting cases,
comparison objectives and an acceptance procedure remains the consumer's job.

```python
from dsp_lab.listening import prepare_abx

result = prepare_abx(
    [{'id': 'vocal-formant-minus3', 'label': 'Vocal, formant -3',
      'first': '/absolute/reference.wav', 'second': '/absolute/candidate.wav',
      'first_sha256': 'EXPECTED_SHA256', 'second_sha256': 'EXPECTED_SHA256'}],
    '/local/abx/session-001',
    answer_key='/local/private/session-001-key.json', seed=20261220,
    trials_per_pair=4, metadata={'question': 'Can these captures be distinguished?'},
)
print(result['index'])
```

Pass real capture hashes, or omit those two fields only when validation was
already performed explicitly by the adapter. The utility always hashes sources
and verifies copied stimulus bytes. `metadata` is a finite JSON object stored
only in the private key. It should record source manifests, source/input hashes,
case selection, timing policy and the predeclared listening protocol.

## API contract

`prepare_abx(pairs, output_dir, *, answer_key, seed, trials_per_pair=4, metadata=None)`
accepts distinct nonempty string pair IDs, optional participant-visible string
labels, and existing `first`/`second` WAV paths. Paths are resolved absolutely.
`seed` must be an explicit integer; trials per pair must be a positive multiple
of four. Every pair gets equal numbers of both A/B processor assignments crossed
with both X choices. The trial order and opaque filenames are reproducible for
a given ordered pair list and seed.

Both output directory and key path must be new. The key must be outside the
public session tree; it is written with mode `0600`. The result contains `index`,
`session`, `answer_key`, `trial_count`, and `session_id`. The public JSON/HTML has
trial labels and opaque audio filenames, without processor identities, source
paths, hashes, seed or correct assignments. The private key contains those
identities, hashes, the seed and assignments. A failed preparation preserves
`failure.json` in its new output directory; original captures remain untouched.
Bad parameters or identity mismatches raise `ValueError`; an existing output/key
raises `FileExistsError`; missing/unreadable files raise their normal `OSError`.

Open `index.html` locally. Buttons play A, B and X from the beginning. Record
whether X matches A or B; no correctness feedback is shown. Export responses
before closing. Responses are held in page memory, not uploaded or automatically
saved. Exported JSON records session ID, trial ID, response and timestamp; it does
not include the answer key. The utility does not grade results or claim to have
listened.

## Blinding and interpretation

Use an independent facilitator. Keep the key, randomization seed, source runs
and implementation details away from participants. Opaque filenames discourage
casual unblinding; browser developer tools, byte comparison, waveform inspection,
level/latency cues or access to the source/key can reveal assignments. This is
experimental blinding for cooperative listeners, not an adversarial security
boundary. Do not publish session folders containing licensed or private audio.

A/B/X balance controls assignment counts, not listener fatigue, training, trial
independence or statistical power. Predeclare case selection, randomization,
listener/trial counts, allowable repeats and a discrimination/equivalence analysis
before collecting responses. Every repeat of a capture is not a new independent
processor/input observation. Use separate sessions for development/training and
held-out material. Repeatedly changing the candidate after listening to held-out
results invalidates that holdout.

All raw capture timing, levels, startup and tails remain audible. If a separate
experiment explicitly uses latency-corrected or level-matched inputs, generate and
label those stimuli separately, retain the raw session, and record the exact
transformation and hashes. A failure to discriminate is not proof of sonic
identity; a formal equivalence claim requires a suitable margin, power and study.
