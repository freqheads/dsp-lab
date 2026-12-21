# Runnable DSP Lab examples

These examples use public APIs and synthetic inputs. They require no FreqHeads
plugin or firmware image. Run them from this checkout after installing DSP Lab.
Output directories must be new.

| Example | Run | Expected result |
| --- | --- | --- |
| [Audio workflow](audio_workflow.py) | `python examples/audio_workflow.py --output /tmp/dsp-lab-audio-demo` | A tone WAV and JSON report measuring approximately -6.0206 dB level change |
| [Firmware workflow](firmware_workflow.py) | `python examples/firmware_workflow.py --output /tmp/dsp-lab-firmware-demo` | A synthetic container, memory/listing/trace report under the chosen directory |
| [Custom chip backend](custom_chip.py) | `python examples/custom_chip.py` | Four 16-bit words decoded into three instructions at addresses 0x100, 0x102, 0x106 |
| [Image-frame reuse](image_frames.py) | `python examples/image_frames.py` | 64 exact synthetic RGBA frames represented by a base, one shared patch and 63 placements; no file I/O |
| [C++ word reader](cpp_words.cpp) | See below | Signed value -524288 from a synthetic 20-bit payload |

The audio example needs the `analysis` extra; the image example needs `images`.
Python firmware examples use the
standard-library-only base package. The C++ example needs a C++17 compiler:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_words.cpp -o /tmp/dsp-lab-words
/tmp/dsp-lab-words
```

Or build without Python using the repository's CMake project:

```sh
cmake -S . -B build/cpp -DDSP_LAB_BUILD_EXAMPLES=ON
cmake --build build/cpp
./build/cpp/dsp-lab-words-example
```

Run `dsp-lab firmware --help` for CLI equivalents. Before implementing a new
binary reader or experiment runner, consult [the API task map](../docs/API.md).
The [generated reference](../docs/reference.md) and
[machine-readable index](../docs/api-index.json) expose the complete public
Python interfaces. The [backend guide](../docs/FIRMWARE.md) documents adding a
real decoder or a C++ executable via the versioned JSON protocol.

## Runtime DSP building blocks (C++17)

`cpp_runtime.cpp` reuses a fixed-size FFT plan, smoothing, fractional delays and lookahead limiting
with distinct precisions, settling rules, floors, ceilings and windows:

```sh
c++ -std=c++17 -I"$(dsp-lab cpp --include-dir)" examples/cpp_runtime.cpp -o /tmp/dsp-lab-runtime
/tmp/dsp-lab-runtime
```

Expected latency fields are `32 128`. CMake builds this as
`dsp-lab-runtime-example` with `DSP_LAB_BUILD_EXAMPLES=ON`, or `cpp-runtime` in
the installed-package consumer example. See [the complete API](../docs/RUNTIME_DSP.md).
