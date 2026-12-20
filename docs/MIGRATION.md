# Initial extraction and compatibility

DSP Lab 0.1.0 extracts shared mechanisms from these exact source revisions:

| Source repository | Baseline commit |
| --- | --- |
| `fatstack-mpc` | `595f362f943de1eaccaa604bb067921ba79ba4c0` |
| `focus-dynamics-mpc` | `73e874ff2cffcd276c5b17f0ade8c706b7f84431` |
| `virion-mpc` | `257184710384c6f64b289fa2d14376a2631f57c2` |
| `voxshift-mpc` | `863a9cc4d96eadc1d1fa304ddde2813e91405f86` |

Source repositories are under https://github.com/freqheads/. FreqHeads MIT
notices are retained in the distribution. Virion source was supplied by the same
owner for this extraction; its repository did not contain a root license file
at the recorded baseline. This package's license applies to the shared source
published here and does not relicense firmware or third-party dependencies.

| Original implementation | Shared module |
| --- | --- |
| FATSTACK/Focus `tools/audio_test.py` | `workspace` |
| FATSTACK/Focus `tools/check_no_audio.py` | `hygiene` |
| FATSTACK `tools/check_host_audio.py` | `sdk_audio` |
| FATSTACK/Focus `tools/compare.py` deterministic probes | Frozen `fatstack_fixtures` / `focus_fixtures` |
| FATSTACK `tools/compare.py` WAV policy, alignment, residual/harmonic rows | `audio`, `fatstack_metrics` |
| Focus `tools/compare.py` float WAV policy, band energy, RMS, raw renderer transport | `audio`, `band_metrics`, `hosts` |
| Virion `comparison/compare.py` | `waveform` |
| Virion `comparison/host.py` | `messages` |
| Virion `comparison/suite.py` event encoding | `midi` |
| Virion `comparison/render_ostirus.py` PCM24 encoding | `pcm` |
| Virion `comparison/run_osc_filter_bank.py` execution and atomic JSON | `campaign`, `provenance` |
| Repeated file-hashing helpers across active tools | `provenance` |

Old command paths remain wrappers/adapters, so existing command lines and
plugin-specific policies survive. New capture manifests add a `dsp_lab` field.
Comparison metric dictionaries retain their previous fields. No audio or dense
sample arrays are moved into the new repository.

Target-specific binary reconstruction, debugging addresses, firmware boot,
SDK simulator patches encoding volatile parameter identities, DSP research,
calibration objectives, and archived reports remain in their source projects.
The new `inspection` module shares the platform tool launch/hash/report
mechanism; it does not generalize architecture-specific interpretation.
VoxShift had only `.gitignore` at baseline, so its integration establishes the
shared dependency and documents future adapter ownership rather than claiming
a migrated experiment suite.

Verification includes one-time baseline comparisons of every procedural probe,
legacy metric dictionaries, MIDI bytes and PCM output against the recorded
source, plus existing consumer tests. Permanent DSP Lab tests cover behavior and
failure paths without needing the source repositories alongside an installation.
