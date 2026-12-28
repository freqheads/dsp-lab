"""Operation-local file/JSON capture; tiny offline fixtures, no DSP or timing."""
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from dsp_lab import provenance
from dsp_lab.provenance import ArtifactSnapshot


class ArtifactSnapshotTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory(prefix='artifact snapshot ')
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name).resolve()
        self.path = self.root / 'record.json'
        self.payload = b'{\r\n"flag":true,"number":1,"items":[{"x":2},null]\r\n}'
        self.path.write_bytes(self.payload)

    @contextmanager
    def reads(self, action=None, error=None):
        original = Path.open
        chunks = []
        acted = False

        class Reader:
            def __init__(inner, stream):
                inner.stream = stream
            def __enter__(inner):
                inner.stream.__enter__()
                return inner
            def __exit__(inner, *args):
                return inner.stream.__exit__(*args)
            def fileno(inner):
                return inner.stream.fileno()
            def read(inner, size=-1):
                nonlocal acted
                if error is not None:
                    raise error
                data = inner.stream.read(size)
                if data:
                    chunks.append((size, len(data)))
                    if action is not None and not acted:
                        acted = True
                        action()
                return data

        def opened(path, *args, **kwargs):
            stream = original(path, *args, **kwargs)
            mode = args[0] if args else kwargs.get('mode', 'r')
            return Reader(stream) if path == self.path and mode == 'rb' else stream

        with patch.object(Path, 'open', opened):
            yield chunks

    def test_json_first_reuses_hashed_bytes_across_duplicate_and_symlink_paths(self):
        link = self.root / 'alias.json'
        try:
            link.symlink_to(self.path)
        except OSError as error:
            self.skipTest(str(error))
        expected = json.loads(self.path.read_text())
        with self.reads() as reads, ArtifactSnapshot() as snapshot:
            self.assertEqual(snapshot.read_json(self.path), expected)
            self.assertEqual(snapshot.identity(link), {
                'path': str(self.path), 'sha256': hashlib.sha256(self.payload).hexdigest()})
            self.assertEqual(snapshot.read_json(link), expected)
            self.assertEqual(snapshot.sha256(self.path), hashlib.sha256(self.payload).hexdigest())
        self.assertEqual(sum(count for _, count in reads), len(self.payload))

    def test_hash_first_json_reopens_and_rehashes_without_silent_refresh(self):
        with self.reads() as reads, ArtifactSnapshot() as snapshot:
            digest = snapshot.sha256(self.path)
            self.assertEqual(snapshot.read_json(self.path), json.loads(self.payload))
            self.assertEqual(snapshot.identity(self.path)['sha256'], digest)
        self.assertEqual(sum(count for _, count in reads), 2 * len(self.payload))

    def test_hash_first_json_detects_different_bytes_even_with_identical_metadata(self):
        status = self.path.stat()
        with ArtifactSnapshot() as snapshot:
            snapshot.sha256(self.path)
            self.path.write_bytes(self.payload.replace(b'"x":2', b'"x":3'))
            with patch.object(Path, 'stat', return_value=status), patch.object(provenance.os, 'fstat', return_value=status):
                with self.assertRaisesRegex(ValueError, 'Artifact changed'):
                    snapshot.read_json(self.path)
            with self.assertRaises(RuntimeError):
                snapshot.identity(self.path)

    def test_each_fresh_scope_hashes_same_size_edits_with_restored_mtime(self):
        status = self.path.stat()
        with ArtifactSnapshot() as first:
            old = first.sha256(self.path)
        self.path.write_bytes(self.payload.replace(b'"x":2', b'"x":3'))
        os.utime(self.path, ns=(status.st_atime_ns, status.st_mtime_ns))
        with ArtifactSnapshot() as second:
            self.assertNotEqual(second.sha256(self.path), old)
            self.assertEqual(second.read_json(self.path)['items'][0]['x'], 3)

    def test_normal_mutation_while_collecting_is_rejected(self):
        with self.reads(action=lambda: self.path.write_bytes(self.payload + b' ')), ArtifactSnapshot() as snapshot:
            with self.assertRaisesRegex(ValueError, 'Artifact changed'):
                snapshot.sha256(self.path)
            with self.assertRaises(RuntimeError):
                snapshot.sha256(self.path)

    def test_replacement_while_collecting_is_rejected(self):
        replacement = self.root / 'replacement.json'
        replacement.write_bytes(self.payload)
        with self.reads(action=lambda: os.replace(replacement, self.path)), ArtifactSnapshot() as snapshot:
            with self.assertRaisesRegex(ValueError, 'Artifact changed'):
                snapshot.read_json(self.path)

    def test_replacement_during_json_parsing_is_rejected_before_publication(self):
        replacement = self.root / 'replacement.json'
        replacement.write_bytes(self.payload)
        original = json.loads

        def parsed_then_replaced(text):
            result = original(text)
            os.replace(replacement, self.path)
            return result

        with patch.object(provenance.json, 'loads', parsed_then_replaced), ArtifactSnapshot() as snapshot:
            with self.assertRaisesRegex(ValueError, 'Artifact changed'):
                snapshot.read_json(self.path)

    def test_symlink_retarget_within_one_operation_is_rejected(self):
        link = self.root / 'alias.json'
        other = self.root / 'other.json'
        other.write_bytes(self.payload)
        try:
            link.symlink_to(self.path)
        except OSError as error:
            self.skipTest(str(error))
        with ArtifactSnapshot() as snapshot:
            snapshot.identity(link)
            link.unlink()
            link.symlink_to(other)
            with self.assertRaisesRegex(ValueError, 'Artifact changed'):
                snapshot.read_json(link)

    def test_nested_json_and_identity_copies_cannot_change_cached_data(self):
        with ArtifactSnapshot() as snapshot:
            data = snapshot.read_json(self.path)
            identity = snapshot.identity(self.path)
            data['items'][0]['x'] = 99
            data['items'].append(False)
            identity['path'] = 'changed'
            identity['sha256'] = 'changed'
            fresh = snapshot.read_json(self.path)
            self.assertEqual(fresh, json.loads(self.payload))
            self.assertIs(type(fresh), dict)
            self.assertIs(type(fresh['items']), list)
            self.assertIs(type(fresh['flag']), bool)
            self.assertIs(type(fresh['number']), int)
            self.assertEqual(list(fresh), ['flag', 'number', 'items'])
            self.assertEqual(snapshot.identity(self.path)['path'], str(self.path))

    def test_missing_file_and_read_failure_preserve_first_exception_then_poison(self):
        with ArtifactSnapshot() as snapshot:
            with self.assertRaises(FileNotFoundError):
                snapshot.identity(self.root / 'missing')
            with self.assertRaises(RuntimeError):
                snapshot.identity(self.path)
        failure = OSError('injected read failure')
        with self.reads(error=failure), ArtifactSnapshot() as snapshot:
            with self.assertRaises(OSError) as found:
                snapshot.sha256(self.path)
            self.assertIs(found.exception, failure)
            with self.assertRaises(RuntimeError):
                snapshot.sha256(self.path)

    def test_text_encoding_newlines_and_BOM_errors_match_existing_json_loads(self):
        for payload in (b'{"broken":', b'\xef\xbb\xbf{}', b'\xff'):
            with self.subTest(payload=payload):
                self.path.write_bytes(payload)
                try:
                    json.loads(self.path.read_text())
                except (UnicodeError, ValueError) as error:
                    expected = type(error)
                else:
                    self.fail('Expected malformed input control')
                with ArtifactSnapshot() as snapshot:
                    with self.assertRaises(expected):
                        snapshot.read_json(self.path)
                    with self.assertRaises(RuntimeError):
                        snapshot.sha256(self.path)

    def test_close_and_context_exception_drop_scope_without_mutating_caller_copy(self):
        snapshot = ArtifactSnapshot()
        with snapshot:
            data = snapshot.read_json(self.path)
        snapshot.close()
        self.assertEqual(data, json.loads(self.payload))
        with self.assertRaises(RuntimeError):
            snapshot.read_json(self.path)
        with self.assertRaises(RuntimeError):
            with snapshot:
                pass
        other = ArtifactSnapshot()
        with self.assertRaisesRegex(LookupError, 'caller failure'):
            with other:
                other.identity(self.path)
                raise LookupError('caller failure')
        with self.assertRaises(RuntimeError):
            other.identity(self.path)

    def test_sibling_empty_containers_do_not_alias_in_returned_JSON(self):
        self.path.write_text('[[],[],{},{}]')
        with ArtifactSnapshot() as snapshot:
            copied = snapshot.read_json(self.path)
            self.assertIsNot(copied[0], copied[1])
            self.assertIsNot(copied[2], copied[3])
            copied[0].append(1)
            copied[2]['changed'] = True
            self.assertEqual(copied[1], [])
            self.assertEqual(copied[3], {})
            self.assertEqual(snapshot.read_json(self.path), [[], [], {}, {}])

    def test_binary_hash_uses_bounded_reads_without_whole_file_helpers(self):
        self.path.write_bytes(b'x' * (3 * 1024 * 1024 + 17))
        expected = provenance.sha256(self.path)
        with self.reads() as reads, patch.object(Path, 'read_bytes', side_effect=AssertionError('whole file read')), ArtifactSnapshot() as snapshot:
            digest = snapshot.sha256(self.path)
            self.assertEqual(digest, expected)
            self.assertEqual(snapshot.identity(self.path)['sha256'], digest)
        self.assertEqual(sum(count for _, count in reads), 3 * 1024 * 1024 + 17)
        self.assertTrue(all(size == 1024 * 1024 for size, _ in reads))

    def test_base_package_import_without_optional_dependencies(self):
        source = '''import sys
sys.path.insert(0, sys.argv[1])
class NoOptional:
    def find_spec(self, fullname, path=None, target=None):
        if fullname.split('.')[0] in ('numpy','scipy','PIL','mido','pedalboard'):
            raise AssertionError('Optional import attempted: ' + fullname)
sys.meta_path.insert(0, NoOptional())
from dsp_lab.provenance import ArtifactSnapshot, sha256, bundle_hashes, toolchain, write_json
with ArtifactSnapshot():
    pass
print('offline base import passed')
'''
        package_parent = str(Path(provenance.__file__).resolve().parent.parent)
        result = subprocess.run([sys.executable, '-I', '-S', '-c', source, package_parent],
                                capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.strip(), 'offline base import passed')


class DeepArtifactSnapshot(unittest.TestCase):
    depth = 600

    def verify_leaf(self, value, kind):
        for _ in range(self.depth):
            self.assertIs(type(value), list if kind == 'list' else dict)
            self.assertEqual(len(value), 1)
            value = value[0] if kind == 'list' else value['k']
        self.assertIs(type(value), dict)
        self.assertEqual(list(value), ['leaf'])
        leaf = value['leaf']
        self.assertIs(type(leaf), list)
        self.assertEqual(len(leaf), 2)
        self.assertIs(leaf[0], True)
        self.assertIs(type(leaf[1]), int)
        return leaf

    def exercise(self, kind):
        opening, closing = ('[', ']') if kind == 'list' else ('{"k":', '}')
        payload = opening * self.depth + '{"leaf":[true,1]}' + closing * self.depth
        decoded = json.loads(payload)
        self.assertEqual(self.verify_leaf(decoded, kind)[1], 1)
        with tempfile.TemporaryDirectory(prefix='deep artifact JSON ') as directory:
            path = Path(directory) / 'record.json'
            path.write_text(payload)
            with ArtifactSnapshot() as artifacts:
                copied = artifacts.read_json(path)
                leaf = self.verify_leaf(copied, kind)
                self.assertEqual(leaf[1], 1)
                leaf[1] = 9
                fresh = artifacts.read_json(path)
                self.assertEqual(self.verify_leaf(fresh, kind)[1], 1)

    def test_valid_six_hundred_level_list(self):
        self.exercise('list')

    def test_valid_six_hundred_level_dict(self):
        self.exercise('dict')


if __name__ == '__main__':
    unittest.main()
