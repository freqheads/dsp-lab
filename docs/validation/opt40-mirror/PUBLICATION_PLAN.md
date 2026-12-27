# Pending mirror-index publication plan

This is a reviewable command plan. No commands below were run by the ownership/documentation follow-up, and there is no publication authorization in this stage.

1. Root completes the mirror-alone consumer comparison against its frozen same-policy baseline. Require exact complete output and the established state/control/FP/automation/reset/tail/partition checks. Preserve failures. The current focused shared results remain valid for this unchanged header; avoid rerunning them merely for relocation.
2. Review the final shared diff. The only runtime edits must remain the four mirror-index expressions; docs and archival probe/recipe/results belong in this repository. Verify `origins.json` and the candidate header hash. Keep the public API/version policy explicit; if root selects a new package version for publication, update `pyproject.toml` and `src/dsp_lab/__init__.py` together and regenerate version-bearing API inventories.
3. In a qualified existing environment, run the required full shared suite and API drift check from the shared root:

   ```sh
   PYTHONPATH=src CXX=/path/to/existing/cxx-wrapper python -m unittest discover -s tests -v
   PYTHONPATH=src python tools/build_api_docs.py --output docs --check
   ```

   Record dependency/toolchain identities and any skips rather than treating skipped optional dependencies as passing. The full required suite naturally includes the already-passed focused contracts; repeat separately only if a new change or failure warrants it.
4. Build distributions into a fresh owned output directory, inspect wheel/sdist membership and verify the packaged runtime header is byte-identical to the selected candidate:

   ```sh
   python -m build --outdir /path/to/owned/mirror-dist
   ```

   Verify both package formats contain `dsp_lab/include/dsp_lab/runtime_paired_real_fft.hpp` with the expected SHA-256. Use an isolated wheel-only environment for import/include discovery and an actual C++17/CMake consumer; avoid an editable/source-tree import in this check. Retain package/header/source/compiler hashes and command results, then clean owned build/dist/environment scratch after useful evidence is saved.
5. Build source and packaged CMake contracts/examples in separate owned trees, enabling `DSP_LAB_BUILD_TESTS=ON` and `DSP_LAB_BUILD_EXAMPLES=ON`. Run the paired tests for both contraction settings and the package consumer. Record actual compiler flags, including any Release optimization flags. Use the existing CMake targets and package/include discovery APIs instead of a parallel harness.
6. Root decides whether the qualified source is ready for commit/publication. Only after separate authorization: publish the immutable shared commit, freshly install that full Git pin in the consumer's chosen environment, prove the actual compiled dependency/header identity, rerun the required consumer integration checks and update both consumer dependency pins consistently. Do not upgrade archived experiment environments or other consumers.
7. Any CPU comparison needs its own declared complete-consumer trial and quiet coordination. Keep all callbacks/CPUs, startup/silence/re-entry, errors and raw pairs under the existing consumer gates. Static UDIV removal is not performance admission. Device deployment, installation, restart and release acceptance remain separately authorized work.
