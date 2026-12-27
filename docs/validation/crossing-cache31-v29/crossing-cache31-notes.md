# Crossing cache31 local kernel qualification

Objective: exact same-platform preservation of v29 crossing evidence while
optionally reusing waveform-verification intermediates. No DSP timing,
complete-consumer, listening, physical-delay or device admission was attempted.

Base: local clean clone of `a565afbbbfeeaeebe193451c12f1a19dc6deb69a`, branch
`codex/crossing-cache31`. The reverse projection is byte-identical to the v29
header, SHA256 `f5789b9c6985c9503506ebba0308981fe7c0b24c1102579d720ff906c71dcacc`.

The new distinctly named `pushWithVerificationScratch` borrows exclusive
caller-owned two-double pair records. It adds no member/configuration storage
or retained pointer. Null or capacity below configured maxComparisonPairs uses
the full unchanged literal verifier, even if one candidate would fit. One event
pipeline serves all entries. Cached values expire after each verification.

The first compiled v1 default gate failed exactly at chronology sample 117,
candidate 0: normalizedDifference was `3eb766a710f5df91` in v29 versus
`3eb766a710f5df92` cached. The rejected header patch, source/binary hashes,
receipt, diagnostic recipe and assembly remain in the `crossing-cache31-rejected-v1*`
files. All 52 normalized quotients matched. The first running squared-difference
sum divergence was j 13: fused `3ecabc38dadd98d9`, separate `3ecabc38dadd98da`.
The two explicit arithmetic trees predicted the observed final bits exactly.
Clang had vectorized cached products separately from their ordered accumulation,
while the literal loop retained a fused multiply-add recurrence.

One justified candidate-only revision adds a Clang-local final-loop
vectorization/interleaving hint. Source expressions, literal/default path and
production contraction settings remain unchanged. No explicit FMA or tolerance
change was introduced. Final assembly has a scalar fused recurrence under
default contraction and no fused recurrence under off for native Apple ARM64
and Zig AArch64 Linux/Cortex-A53 compilation. Cross-target assembly inspection
is not execution or a CPU-cost measurement. Other compilers remain unqualified.

Final native default and off gates each pass both RNE FZ0/FZ1 scopes, with 41,316
push calls, 34,188 complete state checks, 547,040 candidate checks, 31,382,800 raw-double
bit checks and 34,172 FP-boundary checks. Each policy includes 80 cases where the
short view could fit a smaller candidate yet correctly falls back,16 direct
verifier boundaries (including 4,096 pairs and integer/fractional poisoned reads),
6 failed prepare controls, rollover, noise/note changes/quiet/reset/wrap/multiples,
active cached/mixed controls and zero processing allocations/frees. Class size
is 1,632 bytes with alignment 8, matching v29. These counters count observations,
not independent audio cases or performance work.

The inactive candidate 7 bit corruption correctly fails at sample 17. The existing
complete behavioral probe passes against v29 and current under default/off,
with identical 653-byte stdout streams and all internal assertions passing.
The runnable 44.1-kHz example passes. The new Python module's 5 tests pass.
Independent final source review found no blocker in API, ownership, fallback,
projection, docs, example or wrapper. It performed no compilation or execution.

Reproduction command (Apple SDK headers explicitly selected):

```sh
env PYTHONPATH=src CXXFLAGS='-isystem /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1' python3 -m unittest discover -s tests -p test_runtime_period_hints_cache.py -v
```

Commands, source/binary/output hashes, diagnostics, scalar receipts and assembly
excerpts are retained in the adjacent `crossing-cache31-*.json` records. Initial
missing-C++-header and test-local keyword-macro compile failures are preserved;
no candidate ran in those attempts. Disposable compiled binaries, original
header exports, result streams, assembly and Zig caches used DSP Lab
`audio_workspace()` and were removed on success/failure. Final cleanup checks
record known workspace absence and removal of owned Python bytecode caches.
The isolated source clone and Git store remain for review of unique changes.
No interleave30 clone, published environment, consumer source, pin, default,
network, publication, merge or device was changed.
