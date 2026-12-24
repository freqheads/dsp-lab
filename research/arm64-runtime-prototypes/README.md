# ARM64 runtime prototype archive

These unapplied research patches retain the reviewed code behind the rolling
renderer CPU study. Maintained runtime headers and version remain identical to
published DSP Lab dev14 `9f0ef1e3e25f8ff4f285fbb8b0792a1737a77644`.
The archive changes no public API, default, installed skill or consumer pin.

- `rolling-yin-neon-opt-in.patch`: final two-independent-lag ARM64 NEON prototype.
  It retains separately rounded products and compensated-sum operation order;
  `DSP_LAB_ROLLING_YIN_NEON=1` opts in only on ARM64, otherwise scalar remains.
  Use the same macro in every translation unit. This patch has not been promoted.
- `paired-history.patch`: generic same-coordinate multi-history reads with one
  phase/coefficient lookup per tap, independent accumulators and transactional
  output. The existing single-history API remains compatible.
- `paired-history-regression.patch`: small proposed regression additions to the
  existing resampling/noallocation contract; not a huge routine-CI read loop.
- [API proposal](API.md), [exactness proofs](proofs.json), and
  [filtered scalar results/source bindings](study.json) preserve qualification.

## Actual MPC observation

The temporary standalone SDK host ran synthetic harmonic110 at 48 kHz and 128
frames, with 2.667 ms per callback. Each candidate was paired twice with Studio
in alternating AB/BA order. The following cross-candidate means are descriptive;
the candidates were **not** paired against one another.

| Rolling variant | Mean callback, ms | Deadline misses / 2048 |
| --- | ---: | ---: |
| Scalar 9f | 4.473493 | 1436 |
| NEON overlay | 3.908412 | 1424 |
| Paired history overlay | 4.334081 | 1435 |
| Combined overlays | 3.762015 | 1424 |

All five complete untimed preflights matched the bound 9f input/output hashes,
control readback, observer, levels and latency before timing. Timed runs matched
their own preflights. Every rolling variant still missed the deadline. Core IDs
varied among 4/6/7 and all outliers remain in private raw records; public paired
summaries retain each pair, percentiles, maxima and deadline counts. No process
or app dump, raw callback array, recording or binary is copied into this archive.
Owned device binaries and synthetic payloads were removed after execution.

The study used 9f plus explicit source overlays and a private SDK include-order
patch. It must not be described as performance of an unmodified immutable
package. NEON emitted paired ARM64 arithmetic; paired-history accumulation
remained scalar while sharing a coefficient. Seventy combined consumer streams
matched archived baselines exactly. These facts do not establish production
quality, cold-note response, physical monitoring latency or hardware-host
scheduling acceptance. No default promotion is justified by this study.

## Review and reproduce deliberately

Start from the full 9f DSP Lab commit in a disposable checkout. Review and apply
one or both generic patches there; keep production floating-point flags and the
explicit macro policy. Do not alter a historical environment or old evidence.
The exact source/header hashes and synthetic fixture/control/lifecycle policy
are in `study.json`; all raw source/proof artifacts remain at the recorded local
study paths. A new reproduction must bind its own source, include discovery,
binaries and plan. Retained authorizations must not be reused.

VoxShift composition and temporary SDK/driver delta patches are in the
[consumer research archive](https://github.com/freqheads/voxshift-mpc/tree/codex/rolling-renderer-100/research/rolling-runtime-prototypes).
They are research artifacts, not normal build changes. Do not copy generic DSP
implementations into plugin source. Existing native/VST3/voice evidence for 9f
remains evidence for that base; qualifying overlays requires separate gates.
