# Blocked YIN dev32 shared validation

These are retained receipts from completed native shared-library checks of the unpublished `1.2.0.dev32` integration. Retention and cleanup did not rerun tests, builds or packaging. This evidence does not establish a published-pin installation, complete consumer qualification, callback CPU budget or device acceptance.

| Check | Observed result |
| --- | --- |
| Focused Python wrapper | Both methods passed, covering compiler-default/off contracts and the runnable example. |
| Full Python suite | 261 tests, `OK (skipped=6)`, actual exit 0; original receipt and log unchanged. |
| CMake-availability follow-up | Exactly three previously skipped methods passed separately with no skips. The original six-skip result remains intact; three optional external-Vital cases remain unrun. |
| CMake | Configure, build, CTest, example and install all exited 0; 67/67 CTest cases passed and 60 headers were installed. |
| Local wheel/package | All 11 stages exited 0; fresh noneditable wheel base environment had no optional dependencies, all 67 resource hashes matched, 60 sdist headers and required sources matched byte-for-byte, and all three installed-wheel examples passed. The owned outer workspace was removed. |
| API documentation | Generated index changed only package version `dev31` to `dev32`; all 87 public symbol records and `reference.md` remained unchanged. The corrected check's observed exit was 0. |

[status.json](status.json) records the precise scope and skip rows. [index.json](index.json) lists retained file sizes and SHA-256 hashes. Original process arguments, exits, source/resource identities and cleanup fields remain in the copied receipts. [cmake/ctest-summary.json](cmake/ctest-summary.json) contains all 67 result rows and both blocked contract reports; [cmake/blocked-yin-contracts.jsonl](cmake/blocked-yin-contracts.jsonl) preserves their JSON bodies verbatim. The unchanged external raw CTest log is bound by its original SHA-256, `1294e0f0ab9b02f4f070976fc32ed66dcb90f8d41b5b0de2e5c9b2645e01e60c`.

The two blocked recipes each recorded 673,659 checks, zero failures, both native floating-point scopes, all eight phases and zero observed processing/reset C++ allocations or frees. Their bounded dyadic/seeded oracle errors were zero; this is the tested cohort, not a universal error or accumulator-bit-parity claim.

`history/` preserves the first launcher `cwd` conflict before test/compiler launch, the missing-CMake launcher failure before configure, the API check's original exit 1 from stale generated version metadata, and the metadata-retention parser's initial rejection of CTest's padded single-digit rows. Corrections respectively used absolute unittest start paths with `run_case` owning `cwd`, absolute CMake/CTest executables, version-only index regeneration, and whitespace-tolerant summary parsing. Qualification sources and original logs were unchanged by those corrections. [api-check-corrected-observed.json](api-check-corrected-observed.json) explicitly labels the successful API check as a root transcription of an earlier tool observation, rather than a subprocess-generated receipt or rerun.

[cleanup-plan.json](cleanup-plan.json) saved every owned CMake artifact's identity before deletion. [cleanup-result.json](cleanup-result.json) records revalidation and removal of only `/private/tmp/dsp-lab-blocked-yin33-cmake-build` and `/private/tmp/dsp-lab-blocked-yin33-cmake-install`: 1,370 regular files totaling 21,002,943 logical bytes, with both roots absent afterward. The 25,468,928 allocated-byte total is a `stat` observation, not a physical-free-space claim. Source outside validation remained unchanged. The environment, proposal, SDK/tooling, original validation root/raw log and other temporary roots were preserved. No audio, binaries, wheels or environment archives were added here.

YIN background: A. de Cheveigné and H. Kawahara, “YIN, a fundamental frequency estimator for speech and music,” *Journal of the Acoustical Society of America* **111**(4), 1917–1930 (2002), [doi:10.1121/1.1458024](https://doi.org/10.1121/1.1458024). Eight-term blocking is this implementation's engineering change; it is not a method attributed to that paper.
