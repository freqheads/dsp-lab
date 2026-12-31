"""Local path qualification without network mounts or external commands."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from dsp_lab import paths


class PathsTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.os = patch.object(paths.sys, 'platform', 'darwin')
        self.os.start(); self.addCleanup(self.os.stop)
        self.df = patch.object(paths.subprocess, 'run', return_value=subprocess.CompletedProcess(
            [], 0, 'Filesystem blocks used available capacity mounted\n/dev/test 1 0 1 0% /\n', ''))
        self.df.start(); self.addCleanup(self.df.stop)

    def test_local_existing_and_missing(self):
        self.assertEqual(paths.local_path(self.root), self.root)
        missing = self.root / 'missing' / 'leaf'
        self.assertEqual(paths.local_path(missing, exists=False), missing)
        with self.assertRaises(ValueError): paths.local_path(missing)
        file = self.root / 'file'; file.write_bytes(b'x')
        self.assertEqual(paths.relative_path(self.root, 'file'), file)
        self.assertEqual(paths.relative_path(self.root, 'a/b', exists=False), self.root / 'a/b')

    def test_unsafe_spellings_and_receipt_values(self):
        for value in ('relative', 'smb://host/path', '//host/share', '/tmp/../file', '/a\\b'):
            with self.subTest(value=value), self.assertRaises(ValueError): paths.local_path(value)
        for value in ('', '.', '..', 'a//b', 'a/./b', 'a/../b', '/root', 'a\\b', 5):
            with self.subTest(value=value), self.assertRaises(ValueError): paths.relative_path(self.root, value)

    def test_symlink_leaf_ancestor_dangling(self):
        link = self.root / 'link'; link.symlink_to(self.root, target_is_directory=True)
        for value in (link, link / 'missing'):
            with self.assertRaisesRegex(ValueError, 'Symlink'): paths.local_path(value, exists=False)
        broken = self.root / 'broken'; broken.symlink_to(self.root / 'absent')
        with self.assertRaisesRegex(ValueError, 'Symlink'): paths.local_path(broken, exists=False)

    def test_mac_network_failure_and_unknown_platform(self):
        with patch.object(paths.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0, 'server:/dir 1\n', '')):
            with self.assertRaises(ValueError): paths.local_path(self.root)
        with patch.object(paths.subprocess, 'run', side_effect=subprocess.CalledProcessError(1, 'df')):
            with self.assertRaises(subprocess.CalledProcessError): paths.local_path(self.root)
        with patch.object(paths.subprocess, 'run', return_value=subprocess.CompletedProcess([], 0, '', '')):
            with self.assertRaises(ValueError): paths.local_path(self.root)
        with patch.object(paths.sys, 'platform', 'other'):
            with self.assertRaises(ValueError): paths.local_path(self.root)

    def test_linux_longest_mount_and_policy(self):
        text = '1 0 1:1 / / rw - ext4 /dev/a rw\n2 1 2:2 / ' + str(self.root) + ' rw - nfs server:/share rw\n'
        with patch.object(paths.sys, 'platform', 'linux'), patch.object(Path, 'read_text', return_value=text):
            with self.assertRaisesRegex(ValueError, 'nfs'): paths.local_path(self.root)
            self.assertEqual(paths.local_path(self.root, linux_filesystems=('nfs',)), self.root)
        with patch.object(paths.sys, 'platform', 'linux'), patch.object(Path, 'read_text', return_value=''):
            with self.assertRaises(ValueError): paths.local_path(self.root)

    def test_linux_escaped_space_mount(self):
        folder = self.root / 'with space'; folder.mkdir()
        mount = str(folder).replace(' ', r'\040')
        text = f'1 0 1:1 / / rw - nfs server rw\n2 1 2:2 / {mount} rw - tmpfs tmpfs rw\n'
        with patch.object(paths.sys, 'platform', 'linux'), patch.object(Path, 'read_text', return_value=text):
            self.assertEqual(paths.local_path(folder), folder)
