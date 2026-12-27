# Paired-FFT mirror-index preservation study

This isolated candidate changes four expressions in `runtime_paired_real_fft.hpp`, based on immutable DSP Lab commit `3ef60db5648d3bdf6fcd728e77b0e7751f8469e3`. The generic kernel study, enhanced probe, captured drivers, raw scalar results, codegen excerpts and failed harness source belong here. Consumer topology, compile definitions, source/SDK identities and complete-plugin qualification remain in the VoxShift repository at `evidence/blocked-pitch/opt40/mirror01`.

## Invariant and implementation

Both public entry points first admit only a power-of-two `n >= 2`. Every mirror lookup then visits a bin `k` in `[0,n)`. Under those already-checked bounds, `(n-k)&(n-1)` and `(n-k)%n` select exactly the same element, including `k == 0`. The patch changes only unsigned index arithmetic. It preserves every floating-point expression, input scaling, transform boundary, validation/failure order, exact-zero handling and transactional output step. The public API, storage, ownership and latency contract are unchanged. See the [runtime contract](../../RUNTIME_DSP.md#optional-two-real-transform-composition).

| Header | SHA-256 |
| --- | --- |
| Frozen baseline | `13a117e5b7719828f826c1f6b54cf68e6c727c2f78c2e83ba04160009f5f78f0` |
| Isolated candidate | `b05caa88442bffabd571405804fc2e4ecbec1a0a97fcc7c456a4ca75faa2e2a7` |

`mirror-index.patch` retains the exact four-expression diff. It contains no coefficient, numeric-policy, scheduling, approximation or fallback change.

## Completed bounded evidence

The production-context ARM64 assembly was generated from the complete VoxShift translation unit with Zig 0.13.0, `-O2`, target `aarch64-linux-gnu.2.31`, Cortex-A55 and the consumer's existing compiler-default FP settings. The baseline contains four static forward and one inverse paired-FFT UDIV instruction sites. The candidate contains none; the other functions' UDIV counts remain unchanged. The complete paired-function assembly excerpts, opcode inventories and UDIV locations are retained. These are instruction sites, not measured cycles or a CPU saving. The complete-plugin argv and source snapshot identities stay with the consumer.

The enhanced `exact_kernel.cpp` retains the existing numerical/transactional checks and adds byte transcripts. Every power-of-two size from 2 through 8192 plus a repeat of N2, nine signal kinds per size, scaled/default inverse, crossed/in-place overlap, rejected inputs and reset are covered. It uses the active consumer's `double` sample type. Each run passed 886,660 checks and 590,848 comparisons with zero processing allocations. Each produced 389 snapshots of complete output/work arrays and scoped fenv observations, totalling 152,964,136 bytes per role. Baseline and candidate bytes matched within each declared contraction setting:

| Contraction | Exact transcript SHA-256 for both roles |
| --- | --- |
| off | `7b130e8d0dfb9b16ea43bf9ff6d44bc6bf499eb4afcdc49ee6321bcd07af8a74` |
| fast | `2a0da0bb6cf7d908f9e5b9ebd7255ca2d6581a3cbac889678749bf27f29ad819` |

The existing `tests/test_runtime_paired_real_fft.py` kernel contracts and runnable example passed with contraction off and fast. `kernel-results.json`, `existing-focused-suite.json` and `provenance.json` retain raw outcomes, compiler/source/binary/transcript hashes and exact commands. No failed comparison was removed and no tolerance was relaxed.

The later [shared qualification](package01/README.md) passed the full 272-test
suite with three optional external-Vital skips, API drift, wheel/sdist header
checks and affected packaged/source CMake checks. It explicitly records the
development source override separately from interpreter distribution metadata.
A fresh published candidate Git installation and CPU qualification remain
separate gates.

`history/harness01/` preserves the first enhanced probe and failure. That authored harness overwrote its reference arrays with scaled-inverse scratch before the old forward comparison; the baseline failed before the candidate ran. Separate static scratch fixed the harness while retaining the original tests and tolerances. The consumer also retains the assembly-inspection UTF-8 decoder failure; Zig's default DWARF assembly contains non-UTF8 bytes, so byte-preserving decoding was used. No DSP source change fixed either setup failure.

## Reproduction and retention

`origins.json` verifies every relocated file byte-for-byte against its original path, size and SHA-256. The two drivers are verbatim captured execution recipes, with historical absolute paths retained for provenance. They are neither a new supported framework nor portable entry points. Recreate a fresh owned workspace and supply valid baseline/candidate include and compiler paths when repeating them; never overwrite retained results or an installed package.

For a direct repeat of the enhanced probe, compile the unchanged `exact_kernel.cpp` separately against each complete include tree, with the recorded flags and the same compiler, then run each executable with a distinct absolute transcript-file argument. Compare the entire files, status/stdout and fenv snapshots. Repeat for `-ffp-contract=off` and `fast`; equality is required within each setting, not across settings. The maintained entry point for ordinary shared contracts remains:

```sh
PYTHONPATH=src CXX=/path/to/existing/cxx-wrapper python -m unittest discover -s tests -p test_runtime_paired_real_fft.py -v
```

Bulk transcripts, generated executables, full translation-unit assembly and owned compiler caches were removed only after their useful records/source and compact excerpts were verified. The consumer's cleanup receipt records 775,246,390 bytes removed. This Git worktree/source is active and retained for integration. No kernel was rerun merely to relocate this evidence.

## Qualification limits

This is a same-platform focused native preservation result and an ARM64 cross-compilation/codegen result. It establishes no ARM execution, complete-plugin output result, callback deadline/headroom acceptance, listening acceptance or CPU speedup. Source-level equality does not remove the complete-consumer gate: numerical call boundaries and compiler lowering must still be checked under each production toolchain. No pin, installed header, device package or ordinary consumer default changed. No commit, push, pull request or release is part of this stage.

The pending publication checks are enumerated in [PUBLICATION_PLAN.md](PUBLICATION_PLAN.md). They are a plan, not executed results.
