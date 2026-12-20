"""ABX session preparation preserves evidence and balanced hidden assignments."""
import json
from pathlib import Path
import stat
import tempfile
import unittest
import wave

from dsp_lab.listening import prepare_abx
from dsp_lab.provenance import sha256


class ListeningSessions(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup)
        self.root=Path(self.temp.name)
        self.first=self.root/'vendor-reference.wav';self.second=self.root/'candidate.wav'
        for path,value in ((self.first,1),(self.second,2)):
            with wave.open(str(path),'wb') as stream:
                stream.setparams((1,2,48000,0,'NONE','not compressed'))
                stream.writeframes(bytes([value,0])*128)
        self.pairs=[{'id':'vocal/formant-m3','label':'Vocal <case>','first':self.first,
                     'second':self.second,'first_sha256':sha256(self.first)}]

    def prepare(self,name='session',**kwargs):
        return prepare_abx(self.pairs,self.root/name,answer_key=self.root/(name+'-key.json'),
                           seed=42,**kwargs)

    def test_balance_blinding_hashes_and_private_key(self):
        result=self.prepare();public=json.loads(Path(result['session']).read_text())
        key=json.loads(Path(result['answer_key']).read_text())
        self.assertEqual(result['trial_count'],4)
        self.assertEqual({(t['A'],t['correct_answer']) for t in key['trials']},
                         {('first','A'),('first','B'),('second','A'),('second','B')})
        self.assertEqual(stat.S_IMODE(Path(result['answer_key']).stat().st_mode),0o600)
        page=Path(result['index']).read_text()
        self.assertNotIn(str(self.first),page);self.assertNotIn('correct_answer',page)
        self.assertNotIn('vendor-reference',page);self.assertNotIn('candidate.wav',page)
        self.assertIn('Vocal \\u003ccase>',page)
        for trial,assignment in zip(public['trials'],key['trials']):
            paths=[self.root/'session'/trial['audio'][r] for r in ('A','B','X')]
            self.assertEqual(len(set(paths)),3)
            for role,path in zip(('A','B','X'),paths):
                source=self.first if assignment[role]=='first' else self.second
                self.assertEqual(path.read_bytes(),source.read_bytes())

    def test_seed_reproduces_order_and_opaque_names(self):
        a=self.prepare('one');b=self.prepare('two')
        self.assertEqual(Path(a['session']).read_bytes(),Path(b['session']).read_bytes())
        self.assertEqual(a['session_id'],b['session_id'])

    def test_tampering_rejected_before_creating_session(self):
        self.first.write_bytes(b'tampered')
        with self.assertRaisesRegex(ValueError,'hash mismatch'):self.prepare()
        self.assertFalse((self.root/'session').exists())

    def test_existing_paths_remain_untouched(self):
        first=self.prepare();original=Path(first['session']).read_bytes()
        with self.assertRaises(FileExistsError):self.prepare()
        self.assertEqual(Path(first['session']).read_bytes(),original)
        (self.root/'other-key.json').write_text('keep')
        with self.assertRaises(FileExistsError):self.prepare('other')
        self.assertFalse((self.root/'other').exists())

    def test_key_cannot_be_in_public_tree_and_balance_is_required(self):
        with self.assertRaisesRegex(ValueError,'outside'):
            prepare_abx(self.pairs,self.root/'bad',answer_key=self.root/'bad/key.json',seed=42)
        with self.assertRaisesRegex(ValueError,'multiple of four'):self.prepare(trials_per_pair=3)
        with self.assertRaisesRegex(ValueError,'distinct'):
            prepare_abx(self.pairs*2,self.root/'duplicate',answer_key=self.root/'key.json',seed=42)


if __name__=='__main__':unittest.main()
