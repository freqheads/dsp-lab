# Heap-staged setup: native focused evidence

The optional setup paths pass focused native Apple ARM64 correctness checks.
Full shared/package and complete-consumer qualification are still pending.
No SDK worker rerun, device, CPU, deadline or listening result is claimed.
Ordinary preparation remains allocation-free and retains its large-stack
requirement; these results apply to the explicit `prepareHeapStaged` methods.

## Exact numerical checks

[`focused01/streams-production.json`](focused01/streams-production.json) and
[`streams-off.json`](focused01/streams-off.json) compare the full published
a788 source against the revised default, then revised default against heap
setup. Every comparison matches all **22,566,030 output bytes**. There is no
tolerance, fitting, trimming or skipped output. Records include all compiler
arguments, source/header and binary/output hashes. Both use Apple Clang 21 O2
without fast math; one retains production contraction and one forces it off.

The trace includes complete strict bank exports; float/delta preparation and
nearest reduced-grid fallback; all queried periodic/history value/status bits;
quiet, large and nonfinite fallbacks; plan coefficients; cache/session/reset/
wrong-owner observations and object sizes/alignment. Processing exception
observations are compared after explicit clears. Setup allocator exception-
flag/trap timing is outside the API equivalence contract.

## Allocation, ownership and controlled stack

[`focused06/contracts-production.json`](focused06/contracts-production.json)
and [`contracts-off.json`](focused06/contracts-off.json) each pass 856 checks:
all valid-reference new nothrow allocation sites, fresh/prepared reader and
plan rollback, scratch release, invalid references/domains, existing throwing
cache-frame allocation, complete retained cache/session output, owner/reset
transactions, FP controls and zero processing allocations.

Both records include a separate setup-only controlled pthread child. Each
requests/configures **491,520 bytes (480 KiB)**; the native pthread API reports
**503,808 bytes (492 KiB)**, below the predeclared **507,904-byte (496 KiB)**
observed ceiling. Attribute configuration and native stack reporting are
different API observations. All large test/reader owners are heap-owned.
Strict, FloatStored, PreparedFloatDelta, projected plan, Chebyshev cache and
selected Estrin Power9 setup/reprepare/invalid/reset paths complete. No SDK or
audio callback is called by this child.

Compiler static frames are retained in both contract records:

| Selected function | Bytes |
| --- | ---: |
| Strict heap preparation | 192 |
| FloatStored heap preparation | 80 |
| Shared projected-bank arithmetic | 5,392 |
| Chebyshev heap wrapper | 5,216 |
| Selected Power9 heap wrapper | 20,656 |
| Setup-only pthread entry | 128 |

These are individual method frames, not a whole-SDK stack bound. The original
failed worker's ordinary 1,049,808-byte sinc frame and separate 530,192-byte
projection frame are not silently reclassified as passing.

The unchanged existing `test_runtime_resampling.py` also passes both tests,
including its original **zero setup allocations** assertion and analytic/
support thresholds. The candidate include directory was explicitly before
the installed a788 fallback include; the existing test sources were unchanged.
See [`existing-resampling.log`](existing-resampling.log).

## Retained failed attempts

No runtime header changed during these focused attempts. Each directory keeps
its exact test version, launch/hash bindings and failure output.

| Attempt | Retained outcome |
| --- | --- |
| focused01 | Exact streams pass; allocation test stops at an unobservable ordinary-global hook counter check. |
| focused02 | Added hook diagnostics expose inconsistent optimized ordinary-global observations; no pass claimed. |
| focused03 | Volatile hooks exercise valid failure sites; the test incorrectly required a known-refused export to allocate. |
| focused04 | Root-reviewed MAY-allocate invalid-reference resource contract passes all 856 production checks; the small-stack assertion fails without numeric diagnostics. |
| focused05 | All 856 production checks pass; setup returns zero, but requested 524,288 versus reported 536,576 fails an overstrict equality assertion. This attempt remains failed. |
| focused06 | Root-reviewed smaller attribute and stricter observed ceiling pass the complete contracts and setup-only child under both recipes. |

The invalid-reference adjustment permits only what the API already documented:
a refused export may make zero or one staging attempt. Valid-reference exact
allocation-failure gates and every numerical/rollback/default-allocation gate
remain unchanged. The stack adjustment tightens the observed ceiling rather
than accepting a larger measured budget. Generated workspaces/binaries/arrays
belong to DSP Lab context managers and are removed after each comparison/run;
source, concise scalar evidence and all failed attempt bindings remain here.
