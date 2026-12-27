# Optional heap-staged setup: prospective review

Status: shared/package checks completed; see [RESULTS.md](RESULTS.md). No whole
SDK worker rerun, device or performance execution. Base
`a78841f89c93baeea496ae19b5ce8a5354c995ee`, isolated branch
`codex/voxshift-worker41-setup-stack`.

The first pre-test proposal is retained in local commit `1ed7633`; it changed
default preparation allocation behavior. Root review superseded it before any
test. The current proposal preserves ordinary allocation-free sinc setup and
adds explicit `prepareHeapStaged` paths. Existing zero-setup-allocation tests
and quality thresholds are unchanged.

## Trigger and exact call chain

VoxShift Worker41 native01 failed its first capture during worker SDK prepare.
The preserved OS report identifies a stack-guard fault in
`FloatStoredSincReader<double,64,1024,256>::prepare`, with a 496 KiB writable
worker stack. Independent exact native01 assembly measured:

- FloatStored preparation: 1,049,808-byte static frame.
- Later Chebyshev basis reference projection: 530,192-byte static frame.
- RealtimeEngine preparation: 15,808-byte static frame, plus smaller callers.

The sinc source contains 524,800-byte fallback/design banks and a 65,792-byte
narrowed bank; the Chebyshev projection exports another 524,800-byte bank.
Both measured unsafe frames must be covered before any new whole SDK worker
attempt. The original native01 remains failed and unchanged.

## Reviewed source boundary

Four shared runtime headers gain setup-only optional entry points:

1. `runtime_resampling.hpp`: strict `prepareHeapStaged`; stack and heap staging
   call the same literal design/normalization/commit helper.
2. `runtime_resampling_float.hpp`: FloatStored `prepareHeapStaged` stages the
   fallback reader/narrowed bank together and calls nested strict heap setup.
   Ordinary and heap variants call the same narrowing/commit helper. The
   PreparedFloatDelta wrapper adds the matching policy-aware method, sharing
   its existing delta-completion loop.
3. `runtime_cached_chebyshev_history.hpp`: projected-plan heap export staging,
   the same literal projection/commit helper, and a plan-copy overload requiring
   no heap scratch. CachedChebyshev validates metadata, prepares a projected
   plan via that path, then reuses ordinary prepared-plan cache setup.
4. `runtime_cached_power9_history.hpp`: thin heap-projection wrapper preparing
   the small source plan, then calling existing Power9 setup with that prepared
   plan. The qualified VoxShift role selects Estrin Power9, so this caller is
   necessary in addition to the third-header method.

No object members/layout, read expressions, source owner, thread, global stack
default, worker, placement, audio delay or consumer source/pin is changed.
Setup arithmetic expressions are shared literally, but new inline context
requires exact original/default/new-path qualification before a numerical claim.

Allocation/failure behavior is specified in
[`heap-staged-setup.md`](../../api/heap-staged-setup.md). New reader/plan staging
uses nothrow allocation and false+complete rollback; existing cache-frame
allocation/exception transactions remain. All temporary storage is released.

Root's later consumer research selector will default to zero and select only
`reader_.prepareHeapStaged` plus `cachedSource_.prepareHeapStaged` in the common
profile3/backend6/no-hybrid experiment. Current production source/defaults and
requirements are untouched here.

## Prospective gates after final pre-test review

- DSP Lab `compare_git_revision` against full local a788 headers: old versus
  current default streams, then current default versus heap streams, each with
  actual production contraction and contraction off. Emit all coefficient,
  status, output, owner-size, fallback/quiet/nonfinite, copy/reprepare and
  history/reset/session observations; no fitting, tolerance or skipped rows.
- Fault injection at each new nothrow staging site, fresh and previously
  prepared, plus the existing throwing cache-frame allocation. Require exact
  prior bank/flag/stream/session preservation and no leaked scratch. Invalid
  domain/history/prepared-reference cases use their documented allocation order.
- Existing strict zero-setup/processing-allocation check stays unchanged; add
  optional-path setup allocation counts separately and require no processing
  allocations. Preserve all existing analytic/support/error thresholds.
- Candidate opt-in setup only on one explicitly controlled pthread whose
  attribute is 480 KiB and reported stack is positive and at most 496 KiB,
  stack, with large reader/test owners on the heap and explicit RNE. Cover
  strict/FloatStored/PreparedFloatDelta, Chebyshev plan/cache and selected
  Power9 setup/reprepare. Record stack attributes/readback and compiler static
  frames. The two stack APIs need not report identical sizes. No SDK, failed
  worker, pacing or device execution. No baseline-crash
  child without a separate prospective binding.
- Affected shared tests, full shared suite, API/package/header/CMake checks,
  then complete-consumer unfitted qualification under production/off. Root
  owns publication/pin/integration and any subsequent worker authorization.

Use shared DSP Lab temporary workspaces and provenance/comparison APIs, core
limit zero before children, exact source/argv/binary/input hashes, retained
failures and verified owned-scratch cleanup. A kernel or small-stack pass gives
no CPU, callback admission, current MPC project, device or listening result.
