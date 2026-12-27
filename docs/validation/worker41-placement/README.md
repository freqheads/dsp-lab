# Optional worker placement qualification

The branch is based on qualified runtime commit
`a78841f89c93baeea496ae19b5ce8a5354c995ee`. All 64 existing runtime headers
retain their exact bytes. The only additional runtime header is
`dsp_lab/runtime_thread_placement.hpp`.

The first source checkpoint, `ff2acf5`, imports the MIT placement header and
contract test exactly from published commit
[`d3e846f065775c83675aef5d7430f9ff16f81b85`](https://github.com/freqheads/dsp-lab/commit/d3e846f065775c83675aef5d7430f9ff16f81b85).
GitHub CLI independently verified that commit and header blob
`60671f672ae0284eb3629109d855ccb3e1885497`. Its source CMake/docs were resolved
additively onto the newer baseline; the original conflict/setup attempts remain
in `history` and `transplant01`.

The separate `9b68748` source checkpoint adds complete performance-pool
discovery and scoped `restrictTo` operations. Repeated singleton selection can
choose the same CPU in every instance. A shared eligible pool permits OS
scheduling across the full preferred group, without reserving CPUs or moving a
host callback thread automatically. The lease intersects original eligibility,
requires exact effective-mask readback, prevents active retargeting and reports
explicit restoration failure. An independent read-only source review found no
new lifecycle or mask-expansion blocker.

## Completed checks

| Scope | Result |
| --- | --- |
| Exact first transplant | Header/test byte-identical to published source; all old 64 headers unchanged |
| Focused pool contracts and runnable API example | Portable topology/fallback and example pass |
| Strict GNU Linux ARM64 build | Original and extended contracts cross-compile with Cortex-A55, C++17, O2, `_GNU_SOURCE`, pthread and warnings as errors |
| Full Python suite | 272 tests pass, three skips |
| Generated API drift | 87 public Python symbols, no drift |
| Full source CMake build/CTest | All targets build; 71/71 tests pass |
| Wheel and sdist | All 65 packaged header bytes equal tested source; API guide and contract source included |
| Fresh wheel-only consumer | Base import works without site packages; CMake contract/example pass and use installed headers only |
| CMake installation | All 65 installed header bytes equal tested source |
| Cleanup | Every owned case workspace and generated package/build metadata removed; existing dependency environments untouched |

`qualify41.py` records exact commands, source/header identities, import routing,
logs and cleanup in `python01`, `distribution01` and `cmake01`. Each phase uses
the isolated source explicitly and a read-only existing dependency interpreter;
these records do not claim an installed published Git pin. The focused source
and ARM compile receipts are in `transplant02` and `pool01`.

Actual GNU Linux ARM64 affinity execution is not established by the portable
pass or cross-compilation. These are functional source/package checks, with no
CPU timing, MPC/device action, consumer pin/default, audio queue, scheduler
priority, governor or reservation change. Complete consumer correctness,
delivery coverage/age, whole-process CPU and the concurrently loaded project
remain separate gates. This placement pin is optional experiment tooling until
those gates qualify an explicit consumer integration.
