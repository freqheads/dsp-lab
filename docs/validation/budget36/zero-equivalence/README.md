These are generic shared-block correctness records retained from the budget36 work. They belong in DSP Lab validation. Original sources, raw results, empty stderr files, failures and the initial coverage critique are preserved verbatim under `historical/`; `origins.json` binds each copy to its original path, size and SHA-256. No generic header was copied into VoxShift by this retention task.

| Record | Historical scope |
|---|---|
| `zero-equivalence36-initial.cpp`, v1 JSON/stderr | Zero numerical failures, but the phase parameter did not move every active/quiet boundary. This does **not** prove all eight transition phases. The investigator008 critique is retained. |
| Final `zero-equivalence36.cpp`, v2 JSON/stderr | Corrected boundary shifts and explicit onset/quiet/late-quiet/re-entry masks; 1,751,502,632 numeric checks, zero failures, all four masks 255. |
| `zero-equivalence36-grid-default.json`/stderr | Later default-policy record; its successful default comparison does not qualify an optional cadence policy. |
| Focused zero/grid/nominal logs | Initial missing-standard-include compilation failures and corrected wrapper results remain separate. The later nominal policy has distinct publication semantics. |
| Shared full-suite logs/summary | Initial missing Python dependencies and the later completed environment-corrected suite are retained separately. They were not rerun by this validation-only follow-up. |

The historical candidate body is identified as `9dd6876857ad8b33fe9b471f43ba38837d40486a778da6fff22c62618c1a9700`. Its publication qualification comment changed; the published header hash is `93d49aaf828814023476cae04ea6b5a4b13135bfaa856d3fbd25f1f9ba912645`. The optional nominal-cadence policy was added later. Historical compile argv/transitive binary-to-header bindings were not independently retained, so those old results are not relabeled as fresh published-7c qualification.

The fresh follow-up in `published7c-check.json` compares the actual installed package at immutable commit `7c0f17a3e4654168d47b8e6eefb9916699415b96` (`1.2.0.dev36`) with the explicitly supplied frozen old implementation header, SHA-256 `bcb803d48c1f6dbbda94a5b1de41e0a01e7dfad6a951898b67cac436deee03b3`. That frozen header comes from the supplied practical35 tools installation; its tooling commit domain is separate from the historical f391 runtime. The common `runtime_pitch.hpp` dependency is byte-identical in both installations and is bound in the fresh receipt.

The fresh native AArch64 run passed **1,751,502,632 numeric checks with zero failures**. Onset, quiet, late-quiet and re-entry phase masks are each **255**. It retains the final probe's five rates (8/44.1/48/96/192 kHz), eight phase inputs per rate, RNE and both ARM FZ settings, production `-O2` and compiler-default contraction. No fast-math, threshold, input, reset or comparison policy changed. All nine public result members are compared; queried raw/normalized curves cover lags through `maximumLag()+2` on the original query schedule. The original comparator accepts paired NaNs without checking payload identity; finite doubles and signed zeros use byte comparison.

`zero-equivalence36-portable.cpp` changes only the absolute baseline include to the required `DSP_LAB_FROZEN_BLOCKED_YIN_HEADER` macro. `portable-source.diff` preserves that exact edit. The original final source remains untouched. `run-published7c.py` takes explicit include, frozen-header and existing compiler-wrapper paths. A fresh copy of this validation directory is required to rerun it without overwriting retained results:

```sh
/path/to/published7c/bin/python -I -B run-published7c.py \
  --include /path/to/published7c/site-packages/dsp_lab/include \
  --frozen-header /path/to/frozen/runtime_blocked_yin.hpp \
  --compiler /path/to/existing/cxx-wrapper
```

The receipt records actual completed compiler argv, wrapper/compiler version, source/header hashes, all installed shared-header hashes, dependency output, binary identity before cleanup, raw result/stdout/stderr and cleanup. New binaries, dependency scratch and compiler caches used DSP Lab `audio_workspace()` and were removed after execution. Pre-existing historical originals and raw records were preserved.

This verifies the **default sample-cadence shared block** for the declared native platform/compiler/cohort. Optional aligned and nominal cadence intentionally alter estimate publication and are not cross-version equality targets here. This is no speed measurement, complete-plugin output, hardware deadline, audio latency, listening or sound claim. Runtime headers/APIs, Python version, test-suite code, consumer pins and plugin source were not changed by this follow-up.
