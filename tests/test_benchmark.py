"""Timing contracts use synthetic records; no performance verdict is measured."""
import copy
import math
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest

from dsp_lab.benchmark import paired_order, summarize_pairs, validate_sample
from dsp_lab.cpp import include_flags


def sample(wall=4, cpu=3, iterations=2, **metadata):
    return dict(wall_seconds=wall, cpu_seconds=cpu, iterations=iterations, **metadata)


class PairedTiming(unittest.TestCase):
    def test_balanced_order_is_explicit_and_validated(self):
        self.assertEqual(paired_order(4), [('reference','candidate'), ('candidate','reference')]*2)
        for value in (0, -1, True, 1.5, '2'):
            with self.subTest(value=value), self.assertRaises(ValueError):
                paired_order(value)

    def test_validation_keeps_metadata_and_detaches_nested_values(self):
        original = sample(warmup_iterations=0, metadata={'flags': ['-O2']}, checksum='abc')
        result = validate_sample(original)
        result['metadata']['flags'].append('-g')
        self.assertEqual(original['metadata']['flags'], ['-O2'])
        self.assertEqual(result['checksum'], 'abc')
        self.assertEqual(result['wall_seconds'], 4.0)
        for bad in ({}, [], sample(wall=0), sample(wall=True), sample(cpu=-1),
                    sample(iterations=True), sample(iterations=0), sample(warmup_iterations=-1),
                    sample(wall=math.inf), sample(cpu=math.nan), sample(extra={'nan': math.nan}),
                    sample(extra=Path('not-json'))):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                validate_sample(bad)

    def test_all_pairs_raw_metadata_and_per_iteration_statistics_are_retained(self):
        pairs = [
            {'reference': sample(), 'candidate': sample(wall=2,cpu=2),
             'order': ['reference','candidate'], 'case': 'first'},
            {'reference': sample(wall=8,cpu=6,iterations=4),
             'candidate': sample(wall=4,cpu=4,iterations=4),
             'order': ['candidate','reference'], 'case': 'second'},
        ]
        original = copy.deepcopy(pairs)
        report = summarize_pairs(pairs)
        self.assertEqual(pairs, original)
        self.assertEqual(report['pair_count'], 2)
        self.assertEqual(report['filtering'], 'none')
        wall = report['statistics']['wall']
        self.assertEqual(wall['speedup']['median'], 2)
        self.assertEqual(wall['reduction_percent']['median'], 50)
        self.assertEqual(wall['reference_seconds_per_iteration']['median'], 2)
        self.assertEqual(wall['candidate_seconds_per_iteration']['median'], 1)
        self.assertEqual(wall['speedup']['mad'], 0)
        self.assertEqual(report['statistics']['cpu']['speedup']['median'], 1.5)
        self.assertEqual([p['metadata']['case'] for p in report['pairs']], ['first','second'])
        self.assertEqual(report['pairs'][0]['reference'], validate_sample(pairs[0]['reference']))

    def test_slowdowns_and_zero_resolution_cpu_are_not_filtered(self):
        rows = [
            {'reference': sample(wall=1), 'candidate': sample(wall=2)},
            {'reference': sample(wall=8,cpu=0), 'candidate': sample(wall=4,cpu=1)},
        ]
        report = summarize_pairs(rows)
        self.assertEqual(len(report['pairs']), 2)
        self.assertEqual(report['pairs'][0]['derived']['wall']['reduction_percent'], -100)
        self.assertIsNone(report['pairs'][1]['derived']['cpu']['speedup'])
        self.assertEqual(report['statistics']['cpu']['speedup']['undefined_count'], 1)
        self.assertIsNone(report['statistics']['cpu']['speedup']['median'])
        self.assertEqual(report['statistics']['wall']['speedup']['minimum'], .5)

    def test_unmatched_work_and_invalid_order_or_derived_values_fail(self):
        for rows in (None, [], [{}],
                     [{'reference': sample(), 'candidate': sample(iterations=3)}],
                     [{'reference': sample(warmup_iterations=1), 'candidate': sample()}],
                     [{'reference': sample(), 'candidate': sample(), 'order': ['reference','reference']}],
                     [{'reference': sample(wall=1.e300), 'candidate': sample(wall=1.e-300)}],
                     [{'reference': sample(wall=1.e-320, iterations=10**20),
                       'candidate': sample(wall=1.e-320, iterations=10**20)}]):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                summarize_pairs(rows)


@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')), 'C++17 compiler unavailable')
class NativeTimingContract(unittest.TestCase):
    def test_batch_counts_errors_and_no_measured_allocations(self):
        # This is a tiny functional clock/API check, not a retained CPU benchmark.
        source = Path(__file__).parent/'cpp/benchmark_test.cpp'
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory)/'benchmark-contract'
            compiled = subprocess.run([os.environ.get('CXX','c++'), '-std=c++17', '-O2',
                '-Wall','-Wextra','-Werror','-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS','')), *include_flags(),
                str(source), '-o',str(binary)], capture_output=True,text=True,timeout=30)
            self.assertEqual(compiled.returncode,0,compiled.stdout+compiled.stderr)
            result = subprocess.run([str(binary)],capture_output=True,text=True,check=True,timeout=10)
            self.assertEqual(result.stdout.strip(),'benchmark contracts passed')


if __name__ == '__main__':
    unittest.main()
