"""Synthetic archive safety and ownership tests; no device inputs."""
import io
from pathlib import Path
import tarfile
import tempfile
import subprocess
import sys
import unittest
from unittest.mock import patch

from dsp_lab.tar_io import inspect_plain_tar


class TarTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.archive = self.root / 'input.tar'
        self.target = self.root / 'files'

    def write(self, entries):
        with tarfile.open(self.archive, 'w') as bundle:
            for name, kind, raw in entries:
                item = tarfile.TarInfo(name)
                item.type = kind
                if kind == tarfile.REGTYPE: item.size = len(raw)
                if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE): item.linkname = 'elsewhere'
                bundle.addfile(item, io.BytesIO(raw) if kind == tarfile.REGTYPE else None)

    def inspect(self, **kwargs):
        return inspect_plain_tar(self.archive, max_regular_bytes=100, prefix=('Tree',), **kwargs)

    def test_selected_extraction_and_metadata(self):
        self.write([('Tree', tarfile.DIRTYPE, b''), ('Tree/sub/a.SYX', tarfile.REGTYPE, b'123'),
                    ('Tree/readme.txt', tarfile.REGTYPE, b'hello')])
        original = self.archive.read_bytes()
        result = self.inspect(select_extensions=('.syx',), expected_regular_bytes=8,
                              expected_regular_files=2, destination=self.target)
        self.assertEqual((result['regular_bytes'], result['regular_files'], result['selected_files']), (8, 2, 1))
        self.assertEqual((self.target/'sub/a.SYX').read_bytes(), b'123')
        self.assertFalse((self.target/'readme.txt').exists())
        self.assertEqual(len(result['members'][0]['sha256']), 64)
        self.assertEqual(original, self.archive.read_bytes())

    def test_unsafe_names_and_types_no_materialization(self):
        cases = ['../x', '/Tree/a', 'Tree/../a', 'Tree//a', 'Tree/./a', 'Tree/a\\b', 'Other/a']
        for name in cases:
            with self.subTest(name=name):
                self.write([(name, tarfile.REGTYPE, b'x')])
                with self.assertRaises(ValueError): self.inspect(destination=self.target)
                self.assertFalse(self.target.exists())
        for kind in (tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.FIFOTYPE, tarfile.CHRTYPE):
            self.write([('Tree/a', kind, b'')])
            with self.assertRaises(ValueError): self.inspect(destination=self.target)
            self.assertFalse(self.target.exists())

    def test_duplicates_case_collisions_and_allowed(self):
        for names in [('Tree/a','Tree/a'), ('Tree/a','Tree/A')]:
            self.write([(n,tarfile.REGTYPE,b'x') for n in names])
            with self.assertRaises(ValueError): self.inspect()
        self.assertEqual(self.inspect(case_sensitive=True)['regular_files'],2)
        with self.assertRaises(ValueError): self.inspect(case_sensitive=True, allowed_members=('Tree/a',))

    def test_bounds_counts_and_truncation(self):
        self.write([('Tree/a',tarfile.REGTYPE,b'x'*101)])
        with self.assertRaises(ValueError): self.inspect(destination=self.target)
        self.assertFalse(self.target.exists())
        self.write([('Tree/a',tarfile.REGTYPE,b'x')])
        for kw in ({'expected_regular_bytes':2},{'expected_regular_files':2}):
            with self.assertRaises(ValueError): self.inspect(**kw)
        raw = self.archive.read_bytes()
        for bad in (raw[:-1],raw[:1024],raw[:-1024]+b'x'*1024):
            self.archive.write_bytes(bad)
            with self.assertRaises((ValueError,tarfile.TarError)): self.inspect()

    def test_existing_target_symlink_and_cleanup_failure(self):
        self.write([('Tree/a',tarfile.REGTYPE,b'x')])
        self.target.mkdir(); marker=self.target/'original'; marker.write_bytes(b'safe')
        with self.assertRaises(ValueError): self.inspect(destination=self.target)
        self.assertEqual(marker.read_bytes(),b'safe')
        marker.unlink(); self.target.rmdir()
        link=self.root/'link'; link.symlink_to(self.root,target_is_directory=True)
        with self.assertRaises(ValueError): self.inspect(destination=link/'new')
        with patch('dsp_lab.tar_io.shutil.copyfileobj',side_effect=OSError('injected copy failure')):
            with self.assertRaisesRegex(OSError,'injected'): self.inspect(destination=self.target)
        self.assertFalse(self.target.exists())
        self.assertTrue(self.archive.exists())

    def test_file_directory_conflict_cleans_owned_output(self):
        self.write([('Tree/a',tarfile.REGTYPE,b'x'),('Tree/a/b',tarfile.REGTYPE,b'y')])
        with self.assertRaises(OSError): self.inspect(destination=self.target)
        self.assertFalse(self.target.exists())

    def test_sparse_rejected(self):
        self.write([('Tree/a',tarfile.REGTYPE,b'x')])
        with patch.object(tarfile.TarInfo,'issparse',return_value=True):
            with self.assertRaises(ValueError): self.inspect()

    def test_hidden_concatenation_rejected(self):
        self.write([('Tree/a',tarfile.REGTYPE,b'x')])
        raw = self.archive.read_bytes()
        self.archive.write_bytes(raw + raw)
        with self.assertRaisesRegex(ValueError, 'Nonzero'): self.inspect()

    def test_valid_empty_archive(self):
        self.write([])
        self.assertEqual(self.inspect()['members'], [])

    def test_interruption_removes_only_owned_target(self):
        self.write([('Tree/a',tarfile.REGTYPE,b'x')])
        with patch('dsp_lab.tar_io.shutil.copyfileobj',side_effect=KeyboardInterrupt()):
            with self.assertRaises(KeyboardInterrupt): self.inspect(destination=self.target)
        self.assertFalse(self.target.exists())

    def test_no_default_prefix_and_count_validation(self):
        self.write([('file',tarfile.REGTYPE,b'x')])
        self.assertEqual(inspect_plain_tar(self.archive,max_regular_bytes=1)['members'][0]['relative_path'],'file')
        for kw in ({'max_regular_bytes':False},{'max_regular_bytes':0},
                   {'max_regular_bytes':1,'expected_regular_files':True},
                   {'max_regular_bytes':1,'expected_regular_bytes':-1}):
            with self.assertRaises(ValueError): inspect_plain_tar(self.archive,**kw)

    def test_documented_example(self):
        script = Path(__file__).resolve().parents[1] / 'examples/local_inputs.py'
        result = subprocess.run([sys.executable, '-B', str(script)], check=True,
                                capture_output=True, text=True)
        self.assertEqual(result.stdout.strip(), 'ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad')
