import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch
from types import SimpleNamespace

import numpy as np
from scipy.io import wavfile

from dsp_lab import audio, campaign, capture, hosts, pcm, provenance, waveform
from dsp_lab.workspace import audio_workspace


class SharedTools(unittest.TestCase):
    def test_float_input_policy_and_pcm24_roundtrip(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            samples = np.array([[-1, 1], [.5, -.5]], dtype=np.float32)
            path = root / 'float.wav'
            wavfile.write(path, 48000, samples)
            np.testing.assert_array_equal(audio.read_float32_stereo(path), samples)
            with self.assertRaises(ValueError): audio.read_float32_stereo(path, 44100)
            wavfile.write(path, 48000, samples.astype(np.float64))
            with self.assertRaises(ValueError): audio.read_float32_stereo(path)
            pcm.write_pcm24(root / 'pcm.wav', samples.T, 48000)
            rate, decoded = waveform.read_wav(root / 'pcm.wav')
            self.assertEqual(rate, 48000)
            np.testing.assert_allclose(decoded, samples, atol=2**-23)
            with self.assertRaises(ValueError): pcm.write_pcm24(path, samples.T * 2, 48000)

    def test_invalid_waveform_inputs_fail_instead_of_nan_report(self):
        x = np.zeros((2048, 2))
        for bad in (np.full_like(x, np.nan), x[:, 0], np.zeros((2048, 1))):
            with self.assertRaises(ValueError): waveform.compare(x, bad, 48000)
        with self.assertRaises(ValueError): waveform.compare(x, x, 0)
        with self.assertRaises(ValueError): waveform.compare(x, x, 48000, .5)
        json.dumps(waveform.compare(x, x, 192000), allow_nan=False)

    def test_atomic_reports_leave_previous_value_on_invalid_json(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'report.json'
            provenance.write_json(path, {'result': 1})
            with self.assertRaises(ValueError): provenance.write_json(path, {'result': float('nan')})
            self.assertEqual(json.loads(path.read_text()), {'result': 1})
            self.assertEqual(list(Path(directory).glob('*.tmp')), [])
            self.assertEqual(len(provenance.sha256(path)), 64)

    def test_parallel_case_bound_and_errors(self):
        active = 0
        maximum = 0
        lock = threading.Lock()
        def run(value):
            nonlocal active, maximum
            with lock:
                active += 1
                maximum = max(maximum, active)
            with lock: active -= 1
            return value * 2
        self.assertEqual(sorted(campaign.completed_cases(run, range(12), jobs=2)), list(range(0, 24, 2)))
        self.assertLessEqual(maximum, 2)
        with self.assertRaises(ValueError): list(campaign.completed_cases(run, [], jobs=0))
        def fail(_): raise RuntimeError('case failed')
        with self.assertRaisesRegex(RuntimeError, 'case failed'):
            list(campaign.completed_cases(fail, [1]))

    def test_raw_transport_rejects_truncation_and_nonfinite_output(self):
        x = np.zeros((16, 2), dtype=np.float32)
        with patch.object(hosts.subprocess, 'run', return_value=SimpleNamespace(stdout=b'x')):
            with self.assertRaises(ValueError): hosts.render_float32(['renderer'], x)
        with patch.object(hosts.subprocess, 'run', return_value=SimpleNamespace(stdout=np.full_like(x, np.nan).tobytes())):
            with self.assertRaises(ValueError): hosts.render_float32(['renderer'], x)
        result = hosts.render_float32([sys.executable, '-c', 'import sys;sys.stdout.buffer.write(sys.stdin.buffer.read())'], x)
        np.testing.assert_array_equal(result, x)

    def test_raw_transport_explicit_timeout_retains_complete_output(self):
        x = np.zeros((16, 2), dtype=np.float32)
        command = [sys.executable, '-B', '-c', 'import sys;sys.stdout.buffer.write(sys.stdin.buffer.read())']
        np.testing.assert_array_equal(hosts.render_float32(command, x, timeout=2), x)

    def test_raw_transport_timeout_propagates_child_reaped_and_workspace_closes(self):
        x = np.zeros((16, 2), dtype=np.float32)
        with audio_workspace() as scratch:
            pid_path = scratch / 'child.pid'
            command = [sys.executable, '-B', '-c',
                       'import os,pathlib,sys,time;pathlib.Path(sys.argv[1]).write_text(str(os.getpid()));time.sleep(30)',
                       str(pid_path)]
            with self.assertRaises(subprocess.TimeoutExpired) as caught:
                hosts.render_float32(command, x, timeout=2)
            self.assertEqual(caught.exception.cmd, command)
            self.assertEqual(caught.exception.timeout, 2)
            self.assertTrue(pid_path.exists(), 'Child must start for the cleanup check')
            if os.name == 'posix':
                with self.assertRaises(ProcessLookupError):
                    os.kill(int(pid_path.read_text()), 0)
        self.assertFalse(scratch.exists())

    def test_capture_records_controls_hashes_timing_and_refuses_overwrite(self):
        class Effect:
            is_instrument = False
            parameters = {'gain': None}
            gain = 0.
            reported_latency_samples = 11
            def __call__(self, x, rate, **kwargs):
                self.call = (rate, kwargs)
                return x * .5
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / 'input.wav'
            wavfile.write(source, 48000, np.full((2048, 2), .25, np.float32))
            plugin = root / 'Effect.vst3'
            plugin.mkdir()
            (plugin / 'binary').write_bytes(b'local plugin double')
            effect = Effect()
            with patch.object(capture, 'load_plugin', return_value=effect):
                result = capture.capture_effect(plugin, source, root / 'capture', {'gain': 3}, block=128)
                with self.assertRaises(FileExistsError):
                    capture.capture_effect(plugin, source, root / 'capture', {'gain': 3})
            self.assertEqual(result['readback']['gain'], 3)
            self.assertEqual(result['plugin_sha256']['binary'], provenance.sha256(plugin / 'binary'))
            self.assertEqual(effect.call, (48000, {'buffer_size': 128, 'reset': True}))
            self.assertEqual(result['reported_latency_samples'], 11)
            self.assertTrue(result['host_latency_compensation'])
            output = audio.read_float32_stereo(root / 'capture/output.wav')
            np.testing.assert_array_equal(output, np.full((2048, 2), .125, np.float32))
            with patch.object(capture, 'load_plugin', return_value=effect):
                with self.assertRaises(ValueError):
                    capture.capture_effect(plugin, source, root / 'failed', {'unknown': 1})
            self.assertEqual(json.loads((root / 'failed/failure.json').read_text())['status'], 'failed')

    def test_documented_cli_identity_comparison(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            subprocess.run([sys.executable, '-m', 'dsp_lab', 'signal', 'tone', str(root / 'tone.wav'),
                            '--frequency', '1000', '--level-db', '-12'], check=True, capture_output=True)
            source = str(root / 'tone.wav')
            subprocess.run([sys.executable, '-m', 'dsp_lab', 'compare', source, source,
                            '--format', 'float32', '--output', str(root / 'report.json')], check=True, capture_output=True)
            report = json.loads((root / 'report.json').read_text())
            self.assertEqual(report['residual_rms_dbfs'], -240)
            self.assertEqual(report['candidate_offset_frames'], 0)
            self.assertEqual(report['inputs']['candidate']['sha256'], provenance.sha256(source))
            self.assertEqual(report['dsp_lab']['package'], 'freqheads-dsp-lab')




class PhysicalControlReadback(unittest.TestCase):
    def test_host_wrappers_become_json_safe_types_and_coupled_controls_are_checked(self):
        class Wrapped:
            def __init__(self,value):self.value=value
            def __float__(self):return float(self.value)
            def __bool__(self):return bool(self.value)
            def __str__(self):return str(self.value)
        class Plugin:
            parameters={'gain':None,'enabled':None,'mode':None}
            def __init__(self):object.__setattr__(self,'values',{'gain':0,'enabled':False,'mode':'plain'})
            def __setattr__(self,key,value):
                self.values[key]=value
                if key=='mode' and value=='reset':self.values['gain']=0
            def __getattr__(self,key):return Wrapped(self.values[key])
        plugin=Plugin()
        applied=hosts.apply_controls(plugin,{'gain':3,'enabled':True,'mode':'plain'})
        self.assertEqual(json.loads(json.dumps(applied)),{'gain':3.0,'enabled':True,'mode':'plain'})
        with self.assertRaises(ValueError):hosts.apply_controls(plugin,{'gain':3,'mode':'reset'})


if __name__ == '__main__': unittest.main()
