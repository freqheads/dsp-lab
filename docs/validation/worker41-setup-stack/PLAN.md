# Transactional sinc setup scratch: prospective review

Status: source patch only. No test, target execution or failed Worker41 rerun has
been performed for this patch. Base: published
`a78841f89c93baeea496ae19b5ce8a5354c995ee`; branch
`codex/voxshift-worker41-setup-stack`.

## Trigger and scope

VoxShift Worker41 native01 failed its first capture during worker SDK prepare.
The preserved OS report identifies a stack-guard fault in
`FloatStoredSincReader<double,64,1024,256>::prepare`. Independent assembly-only
reconstruction measured its native01 static frame as 1,049,808 bytes, exceeding
the reported 496 KiB writable worker stack. The source contains a 524,800-byte
fallback reader bank and a 65,792-byte narrowed bank, and the nested strict
reader designs another 524,800-byte bank transactionally.

The correction changes only setup scratch storage in
`runtime_resampling.hpp` and `runtime_resampling_float.hpp`. Reader member
layout, signatures, `noexcept`, coefficient arithmetic/normalization, public
reads, sample/phase ownership and latency stay unchanged. No thread creation,
thread/global stack-default, worker, placement, consumer source or pin change.

A separate measured 530,192-byte Chebyshev basis-plan preparation frame is an
additional setup hazard. That method is currently outside this initial patch;
root review must resolve its scope before a whole SDK worker rerun is possible.

## Exact contract change

`WindowedSincReader::prepare` previously made no heap allocation. A valid call
now obtains one value-initialized temporary coefficient bank with nothrow
allocation, returning false on allocation failure. It performs the same literal
design/normalization loop and assigns bank/configuration only after success.
The temporary is deleted on success or failure before return.

`FloatStoredSincReader::prepare` first rejects the same invalid cutoff and
interpolation domain, then obtains one nothrow staging object containing its
temporary fallback reader and narrowed coefficient bank. Nested fallback
prepare obtains the strict reader's one scratch allocation. Failure at either
site returns false without modifying the previous complete reader. Success
copies the same staged tables/flags as before. The ordinary wrapper and
PreparedFloatDelta wrapper still own inline banks and no additional pointer.

Thus valid FloatStored setup has two transient allocations, and ordinary strict
setup has one. Invalid domain calls allocate nothing. Setup remains outside
audio processing; reads, queries and ordinary memberwise copy/move retain their
existing allocation behavior. There is no reader reset method. Setup allocation
and allocator/new-handler side effects are a declared contract change; this
patch makes no setup FP-status/trap-timing equivalence promise.

## Review gates before target execution

Root reviews the exact header/doc diff and the allocation contract above.
Then write/inspect the following focused tests before running them:

1. Complete original/candidate deterministic output streams through DSP Lab
   `compare_git_revision` against full local a788 runtime sources, independently
   under the actual production contraction recipe and `-ffp-contract=off`.
   Include strict bank export, float/nested phase grids, nearest/linear,
   cutoff changes, source-history/periodic reads, fallback/quiet/nonfinite
   output transactions and owner sizes/copy/reprepare. Compare every emitted
   status/value bit without fitting, trimming or tolerances.
2. Allocation failure at every new site: a fresh and previously prepared strict
   reader, FloatStored outer allocation and nested strict allocation, and the
   PreparedFloatDelta wrapper. Require false, no exception, complete old-state
   read/export/view preservation, freed temporary allocations and unchanged
   caller FP controls. Invalid cutoff/interpolation must make zero attempts.
3. Change the existing strict-reader allocation check to assert one setup
   allocation separately from zero processing allocations. Preserve its
   analytic/support/error thresholds and source probes unchanged.
4. Candidate-only setup on one explicitly created, controlled 512 KiB pthread
   stack, with all large reader/test owners on the heap and explicit RNE. Test
   strict/FloatStored/PreparedFloatDelta preparation and repeat/invalid cases;
   no DSP SDK, worker pipeline, pacing, timing or device access. Record the
   stack attribute/readback and actual compiled stack-usage evidence. A
   baseline expected-crash child is optional and requires separate binding;
   it is not permission to rerun the failed whole SDK worker.
5. Affected shared tests, full shared suite, API/package/header/CMake checks,
   then complete-consumer unfitted qualification under production/off. Only
   after a separately reviewed, published immutable pin and complete setup
   hazards are resolved may root authorize a new whole SDK worker attempt.

Use shared DSP Lab temporary workspaces and provenance/compare APIs. Disable
core dumps before any child process, retain exact source/argv/binary/input
hashes and all failures, and remove only owned generated files after durable
evidence. The original native01 evidence remains unchanged. No performance,
callback admission, loaded-project, hardware or listening claim follows.
