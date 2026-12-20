# Use DSP Lab with the FreqHeads plugins

These are source-development integrations. MPC/DAW release installation stays
in each plugin's user guide and does not require Python or DSP Lab.

| Plugin | Repository | Experiment integration |
| --- | --- | --- |
| FATSTACK | [fatstack-mpc](https://github.com/freqheads/fatstack-mpc) | `tools/compare.py`, reference captures, temporary audio/SDK checks |
| Focus DX | [focus-dynamics-mpc](https://github.com/freqheads/focus-dynamics-mpc) | `tools/compare.py`, core transport, VST validation and capture tooling |
| Virion | [virion-mpc](https://github.com/freqheads/virion-mpc) | `comparison/compare.py`, host support, MIDI/PCM, bank experiment execution |
| VoxShift | [voxshift-mpc](https://github.com/freqheads/voxshift-mpc) | Initial shared-tool setup; no DSP implementation or experiment suite exists yet |

In any integrated checkout, create/activate a virtual environment, then run:

```sh
python -m pip install -r requirements-dsp-lab.txt
```

For host experiments, install the additional requirements documented in that
plugin. Continue using its existing commands: they retain plugin-specific
settings, calibration, and expected behavior while calling DSP Lab internally.
See `docs/DSP_LAB.md` in each repository for exact paths and commands. Archived
experiment scripts at older commits continue to use their original tooling.
