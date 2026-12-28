"""Exact same-recipe cache traversal preservation against the frozen dev25 header."""
import json
import os
from pathlib import Path
import shlex
import shutil
import unittest

from dsp_lab.cpp import compare_programs, get_include
from dsp_lab.provenance import sha256

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'tests/cpp/runtime_cached_push_spans_test.cpp'
FROZEN = ROOT / 'tests/cpp/frozen_dev25'
HEADER = Path('dsp_lab/runtime_cached_chebyshev_history.hpp')
FROZEN_SHA = '0c0ca1ac5bd567492025d25486573c5c042acda7d44b47c61ce268fe0ce6e6f2'


@unittest.skipUnless(shutil.which(os.environ.get('CXX', 'c++')), 'C++17 compiler unavailable')
class CachedPushSpanPreservation(unittest.TestCase):
    def flags(self):
        return ['-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', ''))]

    def compare(self, extra=(), candidate_extra=()):
        self.assertEqual(sha256(FROZEN / HEADER), FROZEN_SHA)
        include = get_include()
        flags = [*self.flags(), *extra]
        return compare_programs(SOURCE, [FROZEN, include], [include],
                                compiler=os.environ.get('CXX', 'c++'), flags=flags,
                                candidate_flags=[*flags, *candidate_extra], timeout=120)

    def test_frozen_source_identity(self):
        metadata = json.loads((FROZEN / 'source.json').read_text())
        self.assertEqual(metadata['source_commit'], 'b4796fbdd031515a6bb59392d12bafedd94d8603')
        self.assertEqual(metadata['sha256'], FROZEN_SHA)
        self.assertEqual(sha256(FROZEN / HEADER), FROZEN_SHA)

    def test_exact_observation_stream_for_each_compiler_recipe(self):
        # Comparisons are within a recipe. Contraction-off can change both
        # streams relative to default; cross-recipe identity is not required.
        recipes = (
            ('compiler-default', ()),
            ('contraction-off', ('-ffp-contract=off',)),
            ('rounding-aware', ('-fno-fast-math', '-frounding-math')),
        )
        for name, extra in recipes:
            with self.subTest(recipe=name):
                result = self.compare(extra)
                self.assertTrue(result['equal'], result)
                self.assertIsNone(result['first_differing_byte'])
                a, b = result['variants']
                self.assertGreater(a['bytes'], 100000)  # Complete observations, not only a digest.
                self.assertEqual(a['bytes'], b['bytes'])
                self.assertEqual(a['sha256'], b['sha256'])

    def test_comparison_detects_one_changed_observation_bit(self):
        # Test-output fault control: one candidate observation bit changes.
        # It does not calibrate a numerical tolerance or emulate every DSP bug.
        result = self.compare(candidate_extra=('-DDSP_LAB_TEST_CORRUPT_OBSERVATION=1',))
        self.assertFalse(result['equal'], result)
        self.assertIsNotNone(result['first_differing_byte'])


if __name__ == '__main__':
    unittest.main()
