"""One fresh effect instance per capture, with explicit host timing behavior."""
from pathlib import Path
import numpy as np
from scipy.io import wavfile
from .audio import read_float32_stereo
from .hosts import load_plugin
from .provenance import sha256, toolchain, write_json


def capture_effect(plugin_path, input_path, output_dir, controls, *, sample_rate=48000,
                   block=512, reset=True, plugin_name=None, parameter_atol=1e-6):
    """Capture one float32 stereo input with a fresh effect instance.

    The caller owns parameter names/units and readback tolerance. sample_rate is
    Hz and block is frames per process call. reset selects the host's reset and
    latency-compensation behavior. output_dir must be new; failed runs retain
    failure.json, while successful runs include audio and a provenance manifest.
    """
    if not isinstance(block, int) or block < 1 or sample_rate < 1:
        raise ValueError('Positive sample rate and block size required')
    if not np.isfinite(parameter_atol) or parameter_atol < 0:
        raise ValueError('Finite nonnegative parameter tolerance required')
    source = read_float32_stereo(input_path, sample_rate)
    if not len(source):
        raise ValueError('Empty input')
    plugin_path = Path(plugin_path).resolve(strict=True)
    if not isinstance(controls, dict):
        raise ValueError('Settings must be a JSON object')
    inputs = {'path': str(Path(input_path).resolve()), 'sha256': sha256(input_path)}
    # A VST3 may be a directory bundle. Hash its contents, not the directory name.
    files = sorted(p for p in plugin_path.rglob('*') if p.is_file()) if plugin_path.is_dir() else [plugin_path]
    plugin_hashes = {str(p.relative_to(plugin_path)) if plugin_path.is_dir() else p.name: sha256(p) for p in files}
    output_dir = Path(output_dir)
    # Create before host load: a capture never overwrites another run.
    output_dir.mkdir(parents=True, exist_ok=False)
    try:
        plugin = load_plugin(plugin_path, **({'plugin_name': plugin_name} if plugin_name else {}))
        if plugin.is_instrument:
            raise ValueError('capture-effect requires an effect; use the instrument adapter for MIDI')
        applied = {}
        for key, value in controls.items():
            if key not in plugin.parameters:
                raise ValueError('Unknown parameter: ' + key)
            setattr(plugin, key, value)
            actual = getattr(plugin, key)
            numeric = isinstance(value, (int, float)) and not isinstance(value, bool)
            if (numeric and not np.isclose(float(actual), value, atol=parameter_atol, rtol=0)) or (not numeric and actual != value):
                raise ValueError(f'{key}: requested {value!r}, read back {actual!r}')
            applied[key] = float(actual) if numeric else actual
        # Host audio is (channels, frames); our public arrays are (frames, channels).
        rendered = np.asarray(plugin(source.T.copy(), sample_rate, buffer_size=block, reset=reset)).T
        if rendered.shape != source.shape or not np.isfinite(rendered).all():
            raise ValueError('Invalid effect output')
        dest = output_dir / 'output.wav'
        wavfile.write(dest, sample_rate, rendered.astype('float32'))
        report = {'status': 'captured', 'dsp_lab': toolchain(), 'input': inputs,
                  'plugin': str(plugin_path), 'plugin_name': plugin_name, 'plugin_sha256': plugin_hashes,
                  'settings': controls, 'readback': applied, 'parameter_atol': parameter_atol, 'sample_rate': sample_rate, 'block_size': block,
                  'reset': reset, 'host_latency_compensation': reset,
                  'reported_latency_samples': int(plugin.reported_latency_samples),
                  'output': {'path': dest.name, 'sha256': sha256(dest)}, 'normalization': 'none'}
        write_json(output_dir / 'manifest.json', report)
        return report
    except Exception as error:
        write_json(output_dir / 'failure.json', {'status': 'failed', 'error': str(error), 'dsp_lab': toolchain()})
        raise
