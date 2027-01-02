# Terminal literal provenance

`dsp_lab.terminal_literals` compares caller-supplied literal output with one
explicit owning terminal span. It normalizes selected presentation while
retaining the original character ranges. It does not emulate a terminal,
interpret registers, reconstruct output, select command boundaries or decide
whether an observation qualifies a DSP algorithm.

```python
from dsp_lab.terminal_literals import (
    TerminalLiteralPolicy, normalize_terminal_literal,
    match_ordered_terminal_literals,
)

policy = TerminalLiteralPolicy(
    csi=True, ascii_whitespace=True, numeric_highlight_braces=True)
raw = 'show first\r\nvalue=\x1b[31m$12\x1b[0m\r\n'
needle = 'show first\nvalue={$12}'
match, = match_ordered_terminal_literals(raw, [needle], policy=policy)
print(match.raw_start, match.raw_stop)
```

Run `python examples/terminal_literals.py` for two independently anchored
observations with identical values. The example starts no process and reads no
external logs.

`TerminalLiteralPolicy(csi=False, ascii_whitespace=False,
numeric_highlight_braces=False)` is immutable. All removals are opt-in; the
policy argument is required on both functions. Fields must be actual booleans.

* `csi` removes only complete ANSI CSI sequences matching ESC `[` followed by
  parameter bytes `0x30..0x3f`, intermediate bytes `0x20..0x2f`, and a final byte
  `0x40..0x7e`. Other and incomplete escapes remain literal.
* `ascii_whitespace` removes space, tab, CR, LF, FF and VT. Unicode whitespace
  remains literal.
* `numeric_highlight_braces` removes braces around numeric `{$HEX}` tokens.
  At least one hexadecimal digit is required. Any unmatched or non-numeric
  brace in the input raises `ValueError`; it is never silently discarded.

All other characters, including case, unknown controls, escape sequences,
non-ASCII characters and punctuation, remain literal. Removing presentation
does not infer the effects of cursor movement, line erasure or screen redraws.
Use a policy only after establishing that its removals represent presentation
in the specific captured format. Keep the raw input and its provenance.

`normalize_terminal_literal(raw: str, *, policy: TerminalLiteralPolicy)` returns
an immutable `NormalizedTerminalLiteral` with `text` and `raw_length`.
Its `raw_range(start, stop)` maps a nonempty normalized interval to a half-open
original input interval. The range starts at the first retained character and
ends one past the last retained character; removed prefix/suffix presentation
is excluded. Removed internal presentation remains inside the enclosing range.
Invalid, empty, noninteger or out-of-range intervals raise `ValueError` without
clamping. The factory constructs the mapping; direct record construction is
not a supported mapping-validation entry point.

Offsets count Python characters. If the caller decodes raw bytes with Latin-1,
each character corresponds to exactly one original byte, so these offsets also
index those unchanged bytes. Other encodings require a separate caller-owned
byte mapping. A subrange can cut through a presentation token; its enclosing
raw range need not be a standalone valid input to strict brace normalization.

`match_ordered_terminal_literals(raw: str, needles: Iterable[str], *, policy:
TerminalLiteralPolicy)` returns an immutable tuple of `TerminalLiteralMatch`
records. Each has `needle_index`, `normalized_start`, `normalized_stop`,
`raw_start` and `raw_stop`. Every complete normalized needle is found from the
previous match's normalized end, so occurrences cannot overlap or be reused.
The caller must include command/log anchors in each needle and supply the exact
owning raw span; the function searches no other span and invents no anchors.

The first missing or normalized-empty required needle raises
`TerminalLiteralMismatch`, a `ValueError` with `needle_index` and `empty`
attributes. No partial match list is returned and no raw or needle content is
included in that error. An empty iterable succeeds with an empty tuple, which
is distinct from a failed required match. Invalid input/policy types raise
`TypeError`; malformed highlight syntax raises `ValueError`.

These are offline, allocating, stateless operations. The normalizer retains
normalized text and segment metadata, not a copy of the raw input. Ownership
of raw captures, hashes, span selection, filenames, command ordering, fixture
protocols and acceptance remains with the caller. There is no I/O, child
process, hidden cache, global state or cleanup requirement inside this API.
Callers should use bounded command spans and DSP Lab workspaces for disposable
captures. Normalization storage grows with the input and retained segments;
matching additionally stores one range record per required literal.

Run the behavioral contracts with:

```sh
python -m unittest discover -s tests -p test_terminal_literals.py -v
```
