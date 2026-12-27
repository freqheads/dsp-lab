# Actual-thread observations qualification

This optional diagnostic API is based only on published commit
`8ab2dd68f2c4a01ec5f209355d6c2ea31759b7ec`. It adds no DSP kernels or default
processing changes. `summary.json` binds the two changed/new headers.

The complete shared suite ran 272 tests successfully, with six skips. A separate
three-test CMake follow-up passed the three skipped dependency-pin checks; only
the three externally supplied optional Vital-header cases remain unexecuted.
See the full and follow-up process records and logs. API reference drift checks
passed. Wheel/sdist, all 64 packaged headers, a separate wheel install, wheel
CMake consumer, source CMake contracts and CMake install passed.

`linux-api38.cpp` and `linux-cross.json` retain an AArch64 Cortex-A55 declaration/
assembly check. This is cross-compilation, not execution on Linux or hardware.
Native actual-thread checks ran on macOS; injected queries exercise unsupported,
failed, partial and explicit-TID routing. No CPU timing or hard-real-time claim,
actual audio-host admission or device action is established here.

`history/` retains failed setup attempts. Recipes contain historical absolute
paths as provenance; recreate owned environments and supply a valid C++17 SDK
wrapper/CMake when repeating them. Temporary wheels, build trees, assembly,
caches and wheel-only environments are disposable after final Git-pin
verification; maintained source and concise records remain here.
