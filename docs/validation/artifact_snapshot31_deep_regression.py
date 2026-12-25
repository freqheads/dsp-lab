"""Pending bounded deep-JSON regression; source-only until quiet END.

Run against the current helper before applying any correction. json.loads must
accept each fixture; verification walks one level at a time without recursive
container equality or changing the interpreter recursion limit.
"""
import json
from pathlib import Path
import tempfile
import unittest

from dsp_lab.provenance import ArtifactSnapshot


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
    unittest.main(verbosity=2)
