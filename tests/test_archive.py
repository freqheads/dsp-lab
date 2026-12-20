"""Archived-capture reuse verifies bytes and policy without loading a host."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from dsp_lab.archive import validate_capture_archive
from dsp_lab.provenance import bundle_hashes, sha256


class CaptureArchive(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory()
        self.addCleanup(self.scratch.cleanup)
        self.root = Path(self.scratch.name)
        self.source = self.root/'input.dat'; self.source.write_bytes(b'input capture bytes')
        self.output = self.root/'output.dat'; self.output.write_bytes(b'output capture bytes')
        self.plugin = self.root/'reference.bundle'; self.plugin.mkdir()
        (self.plugin/'code.dat').write_bytes(b'reference code')
        self.path = self.root/'manifest.json'
        self.manifest = {'status':'captured', 'plugin_sha256':bundle_hashes(self.plugin),
            'input':{'sha256':sha256(self.source)}, 'output':{'sha256':sha256(self.output)},
            'sample_rate':48000, 'block_size':128, 'reset':False,
            'settings':{'amount':3, 'enabled':True, 'mode':'A'},
            'readback':{'amount':3.01, 'enabled':True, 'mode':'A'},
            'source':{'revision':'historical-revision'}}
        self.save()

    def save(self):
        self.path.write_text(json.dumps(self.manifest))

    def validate(self, **kwargs):
        return validate_capture_archive(self.path,self.source,self.output,
            plugin_path=self.plugin,**kwargs)

    def test_nested_and_flat_manifests_preserve_archived_provenance_and_bytes(self):
        before = self.path.read_bytes()
        result = self.validate(expected={'sample_rate':48000,'reset':False,
            'settings':self.manifest['settings']},readback=self.manifest['settings'],numeric_atol=.02)
        self.assertEqual(result,self.manifest)
        self.assertEqual(self.path.read_bytes(),before)
        for label in ('input','output'):
            self.manifest[label+'_sha256'] = self.manifest.pop(label)['sha256']
        self.save()
        self.assertEqual(self.validate(),self.manifest)

    def test_changed_input_output_or_bundle_is_rejected(self):
        for file in (self.source,self.output,self.plugin/'code.dat'):
            original = file.read_bytes()
            file.write_bytes(original+b'changed')
            with self.subTest(file=file.name), self.assertRaises(ValueError):self.validate()
            file.write_bytes(original)
        (self.plugin/'additional.dat').write_bytes(b'new bundle member')
        with self.assertRaises(ValueError):self.validate()

    def test_conflicting_dual_hash_and_missing_identity_are_rejected(self):
        self.manifest['output_sha256'] = 'incorrect';self.save()
        with self.assertRaises(ValueError):self.validate()
        del self.manifest['output_sha256']; del self.manifest['input'];self.save()
        with self.assertRaises(ValueError):self.validate()

    def test_exact_policy_checks_nested_controls_and_bool_types(self):
        for expected in ({'sample_rate':44100},{'block_size':32},{'reset':0},
                         {'settings':{'amount':3,'enabled':1,'mode':'A'}},
                         {'normalization':'none'}):
            with self.subTest(expected=expected),self.assertRaises(ValueError):
                self.validate(expected=expected)

    def test_readback_tolerance_types_and_finite_values(self):
        self.validate(readback={'amount':3},numeric_atol=.02)
        for readback in ({'amount':3},{'enabled':1},{'mode':'B'},{'missing':1}):
            with self.subTest(readback=readback),self.assertRaises(ValueError):
                self.validate(readback=readback)
        for value in (float('nan'),float('inf')):
            with self.subTest(value=value),self.assertRaises(ValueError):
                self.validate(readback={'amount':value})
            self.manifest['readback']['amount']=value;self.save()
            with self.assertRaises(ValueError):self.validate()
        self.manifest['readback']['amount']=3;self.manifest['readback']['enabled']=1;self.save()
        with self.assertRaises(ValueError):self.validate(readback={'enabled':True})

    def test_invalid_manifest_status_and_arguments(self):
        for value in (True,-1,float('nan'),float('inf')):
            with self.subTest(value=value),self.assertRaises(ValueError):self.validate(numeric_atol=value)
        self.manifest['status']='failed';self.save()
        with self.assertRaises(ValueError):self.validate()
        self.path.write_text('[]')
        with self.assertRaises(ValueError):self.validate()
        with self.assertRaises(ValueError):self.validate(expected=[])

    def test_bundle_hashes_are_portable_sorted_and_nonempty(self):
        nested=self.plugin/'sub';nested.mkdir();(nested/'member.dat').write_bytes(b'member')
        self.assertEqual(list(bundle_hashes(self.plugin)),['code.dat','sub/member.dat'])
        self.assertEqual(bundle_hashes(self.source),{'input.dat':sha256(self.source)})
        empty=self.root/'empty';empty.mkdir()
        with self.assertRaises(ValueError):bundle_hashes(empty)
        with self.assertRaises(FileNotFoundError):bundle_hashes(self.root/'missing')

    def test_archive_import_has_no_optional_host_analysis_dependencies(self):
        env=dict(os.environ,PYTHONPATH=str(Path(__file__).resolve().parents[1]/'src'))
        result=subprocess.run([sys.executable,'-S','-c',
            "import sys; import dsp_lab.archive; assert 'numpy' not in sys.modules; assert 'pedalboard' not in sys.modules"],
            env=env,capture_output=True,text=True)
        self.assertEqual(result.returncode,0,result.stderr)


if __name__ == '__main__': unittest.main()
