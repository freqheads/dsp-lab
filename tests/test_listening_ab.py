"""Qualitative A/B keeps raw bytes and private assignments outside its page."""
import hashlib
import inspect
import json
from pathlib import Path
import shutil
import stat
import struct
import subprocess
import sys
import unittest
from unittest.mock import patch
import wave

from dsp_lab import listening
from dsp_lab.provenance import sha256
from dsp_lab.workspace import audio_workspace


class QualitativeListening(unittest.TestCase):
    def setUp(self):
        workspace = audio_workspace()
        self.root = workspace.__enter__()
        self.addCleanup(workspace.__exit__, None, None, None)
        self.sources = []
        for number in range(4):
            source = self.root/f'private-processor-{number}.wav'
            if number < 2:
                with wave.open(str(source), 'wb') as stream:
                    stream.setparams((1, 2, 48000, 0, 'NONE', 'not compressed'))
                    stream.writeframes(struct.pack('<h', number+1)*128)
            else:
                # Explicit Float32 WAV bytes, copied without a decoder or NumPy.
                data = struct.pack('<f', (number+1)/16)*128
                fmt = struct.pack('<HHIIHH', 3, 1, 48000, 48000*4, 4, 32)
                source.write_bytes(b'RIFF'+struct.pack('<I', 36+len(data))+b'WAVE'
                                   +b'fmt '+struct.pack('<I', 16)+fmt
                                   +b'data'+struct.pack('<I', len(data))+data)
            self.sources.append(source)
        self.pairs = [dict(id=f'private-plugin/setting-{i}',
                           label=f'Private label {i} </script>',
                           first=self.sources[2*i], second=self.sources[2*i+1],
                           first_sha256=sha256(self.sources[2*i]),
                           second_sha256=sha256(self.sources[2*i+1]))
                      for i in range(2)]

    def prepare(self, name='session', **kwargs):
        return listening.prepare_ab(self.pairs, self.root/name,
                                    answer_key=self.root/(name+'-key.json'), seed=42,
                                    **kwargs)

    def test_two_cases_four_raw_assets_and_private_assignments(self):
        before = {str(p): p.read_bytes() for p in self.sources}
        result = self.prepare(metadata={'private_note': 'PRIVATE_METADATA'})
        public = json.loads(Path(result['session']).read_text())
        key = json.loads(Path(result['answer_key']).read_text())
        page = Path(result['index']).read_text()
        public_text = page+Path(result['session']).read_text()
        self.assertEqual(result['case_count'], 2)
        self.assertEqual(result['asset_count'], 4)
        self.assertEqual([c['id'] for c in public['cases']], ['C0001', 'C0002'])
        self.assertEqual([c['label'] for c in public['cases']], ['Case 1', 'Case 2'])
        media = list((self.root/'session/media').iterdir())
        self.assertEqual(len(media), 4)
        self.assertTrue(all(p.is_file() and not p.is_symlink() for p in media))
        self.assertEqual({sha256(p) for p in media}, {sha256(p) for p in self.sources})
        for private in (str(self.root), 'private-plugin', 'Private label',
                        'private-processor', 'PRIVATE_METADATA', 'first', 'second',
                        'sha256', 'seed', 'pair_id', 'correct_answer'):
            self.assertNotIn(private, public_text)
        self.assertEqual(stat.S_IMODE(Path(result['answer_key']).stat().st_mode), 0o600)
        by_id = {p['id']: p for p in key['pairs']}
        for case, assignment in zip(public['cases'], key['cases']):
            self.assertEqual(case['id'], assignment['case_id'])
            pair = by_id[assignment['pair_id']]
            self.assertEqual({assignment['A'], assignment['B']}, {'first', 'second'})
            for button in ('A', 'B'):
                asset = self.root/'session'/case['audio'][button]
                source = Path(pair[assignment[button]]['path'])
                self.assertEqual(asset.read_bytes(), before[str(source)])
        self.assertEqual({str(p): p.read_bytes() for p in self.sources}, before)
        self.assertEqual(key['metadata'], {'private_note': 'PRIVATE_METADATA'})
        self.assertNotIn('trials', public)
        self.assertIn('controls preload="none"', page)
        for network in ('fetch(', 'XMLHttpRequest', 'sendBeacon', 'https://', 'http://'):
            self.assertNotIn(network, page)

    def test_content_deduplication_reuses_assets_across_cases(self):
        identical = self.root/'different-private-name.wav'
        shutil.copyfile(self.sources[0], identical)
        self.pairs[1]['first'] = identical
        self.pairs[1]['first_sha256'] = sha256(identical)
        result = self.prepare()
        public = json.loads(Path(result['session']).read_text())
        references = [p for c in public['cases'] for p in c['audio'].values()]
        self.assertEqual(result['asset_count'], 3)
        self.assertEqual(len(set(references)), 3)
        self.assertEqual(len(list((self.root/'session/media').iterdir())), 3)

    def test_seed_reproduces_case_assignments_and_opaque_assets(self):
        a = self.prepare('one')
        b = self.prepare('two')
        self.assertEqual(Path(a['session']).read_bytes(), Path(b['session']).read_bytes())
        self.assertEqual(Path(a['index']).read_bytes(), Path(b['index']).read_bytes())
        ka = json.loads(Path(a['answer_key']).read_text())
        kb = json.loads(Path(b['answer_key']).read_text())
        self.assertEqual(ka, kb)
        for c in json.loads(Path(a['session']).read_text())['cases']:
            for path in c['audio'].values():
                self.assertEqual((self.root/'one'/path).read_bytes(),
                                 (self.root/'two'/path).read_bytes())

    def test_key_must_resolve_outside_public_tree_including_symlinks(self):
        with self.assertRaisesRegex(ValueError, 'outside'):
            listening.prepare_ab(self.pairs, self.root/'bad',
                                 answer_key=self.root/'bad/key.json', seed=42)
        (self.root/'link').symlink_to(self.root, target_is_directory=True)
        with self.assertRaisesRegex(ValueError, 'outside'):
            listening.prepare_ab(self.pairs, self.root/'session',
                                 answer_key=self.root/'link/session/key.json', seed=42)
        self.assertFalse((self.root/'bad').exists())
        self.assertFalse((self.root/'session').exists())

    def test_tampering_and_existing_paths_are_rejected_before_output(self):
        self.pairs[0]['first_sha256'] = '0'*64
        with self.assertRaisesRegex(ValueError, 'hash mismatch'):
            self.prepare()
        self.assertFalse((self.root/'session').exists())
        self.pairs[0]['first_sha256'] = sha256(self.sources[0])
        result = self.prepare()
        original = Path(result['session']).read_bytes()
        with self.assertRaises(FileExistsError):
            self.prepare()
        self.assertEqual(Path(result['session']).read_bytes(), original)
        (self.root/'other-key.json').write_text('KEEP')
        with self.assertRaises(FileExistsError):
            self.prepare('other')
        self.assertFalse((self.root/'other').exists())
        self.assertEqual((self.root/'other-key.json').read_text(), 'KEEP')

    def test_failed_copy_is_detected_and_public_failure_has_no_private_paths(self):
        original = {str(p): p.read_bytes() for p in self.sources}

        def corrupt(source, destination):
            Path(destination).write_bytes(b'changed')

        with patch.object(listening.shutil, 'copyfile', side_effect=corrupt):
            with self.assertRaisesRegex(ValueError, 'Copied stimulus hash mismatch'):
                self.prepare()
        failure = json.loads((self.root/'session/failure.json').read_text())
        self.assertEqual(failure, {'status': 'failed', 'error_type': 'ValueError'})
        self.assertFalse((self.root/'session-key.json').exists())
        self.assertEqual({str(p): p.read_bytes() for p in self.sources}, original)

    def test_bad_protocol_arguments_do_not_create_session(self):
        for seed in (None, True, 1.5):
            with self.assertRaisesRegex(ValueError, 'integer seed'):
                listening.prepare_ab(self.pairs, self.root/'bad',
                                     answer_key=self.root/'key.json', seed=seed)
        for metadata in ([], {'value': float('nan')}):
            with self.assertRaises(ValueError):
                self.prepare(metadata=metadata)
        for pairs in ([], self.pairs*2, [{'id': 'a'}], ['not a pair']):
            with self.assertRaises(ValueError):
                listening.prepare_ab(pairs, self.root/'bad',
                                     answer_key=self.root/'key.json', seed=42)
        self.assertFalse((self.root/'session').exists())
        self.assertFalse((self.root/'bad').exists())

    def test_original_abx_default_page_and_assignments_are_frozen(self):
        # Frozen at a84, before the optional A/B API was added, using the same
        # generated PCM16 fixture, ordered pair and seed as test_listening.py.
        result = listening.prepare_abx(
            [{'id': 'vocal/formant-m3', 'label': 'Vocal <case>',
              'first': self.sources[0], 'second': self.sources[1],
              'first_sha256': sha256(self.sources[0])}],
            self.root/'abx', answer_key=self.root/'abx-key.json', seed=42)
        self.assertEqual(result['trial_count'], 4)
        self.assertEqual(len(list((self.root/'abx/media').iterdir())), 12)
        self.assertEqual(sha256(result['session']),
                         '2a68990423b6b0f953be460f1bff36e5b0b1fb618a9d0b6855cbf24771f1f54f')
        self.assertEqual(sha256(result['index']),
                         '0667bbc776ed26dc23453884b34c0f65738724b886372128cacaf42ccc343128')
        self.assertEqual(hashlib.sha256(inspect.getsource(listening.prepare_abx).encode()).hexdigest(),
                         '6ad638a091db75b60ba16172541b861fce5a893db6bb212b5305423c321ad201')

    def test_synthetic_example_creates_two_cases_and_four_assets(self):
        example = Path(__file__).resolve().parents[1]/'examples/listening_ab.py'
        result = subprocess.run([sys.executable, str(example), '--output',
                                 str(self.root/'example'), '--answer-key',
                                 str(self.root/'example-key.json')],
                                capture_output=True, text=True, check=True)
        report = json.loads(result.stdout)
        self.assertEqual(report['case_count'], 2)
        self.assertEqual(report['asset_count'], 4)
        self.assertEqual(len(list((self.root/'example/media').glob('*.wav'))), 4)


if __name__ == '__main__':
    unittest.main()
