"""Serial process timing is evidence about one declared workload, not audio parity."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import benchmark_programs
@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++ compiler unavailable')
class CppBenchmark(unittest.TestCase):
    def test_alternating_pairs_and_deterministic_outputs(self):
        with tempfile.TemporaryDirectory(prefix='benchmark caller ') as folder:
            source=Path(folder)/'probe.cpp';source.write_text('#include <cstdio>\nint main(){std::puts("fixed workload");}\n')
            report=benchmark_programs(source,[],[],compiler=os.environ.get('CXX','c++'),flags=['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))],repetitions=3,warmups=1)
            self.assertTrue(report['stdout_equal'])
            self.assertGreater(report['speedup'],0)
            self.assertEqual([r['variant'] for r in report['runs']],['reference','candidate','candidate','reference','reference','candidate'])
            self.assertTrue(all(len(r['wall_seconds'])==3 for r in report['variants']))
            self.assertTrue(all(r['wall_seconds']>0 for r in report['runs']))
            self.assertEqual(source.read_text(),'#include <cstdio>\nint main(){std::puts("fixed workload");}\n')
            scratch=Path(report['variants'][0]['build_argv'][-1]).parent
            self.assertFalse(scratch.exists())
    def test_rejects_bad_counts_before_compilation(self):
        for kwargs in [{'repetitions':2},{'repetitions':True},{'warmups':-1},{'timeout':float('nan')},{'timeout':0}]:
            with self.assertRaises(ValueError):benchmark_programs(Path('missing.cpp'),[],[],**kwargs)
    def test_run_failure_is_not_a_timing_success(self):
        with tempfile.TemporaryDirectory(prefix='benchmark failure ') as folder:
            source=Path(folder)/'probe.cpp';source.write_text('int main(){return 7;}\n')
            with self.assertRaises(subprocess.CalledProcessError):
                benchmark_programs(source,[],[],compiler=os.environ.get('CXX','c++'),flags=['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))],repetitions=3,warmups=0)

    def test_distinct_candidate_flags_are_recorded_and_not_ignored(self):
        with tempfile.TemporaryDirectory(prefix='benchmark flags ') as d:
            source=Path(d)/'probe.cpp'
            source.write_text('#include <cstdio>\n#ifndef VALUE\n#define VALUE 1\n#endif\nint main(){std::printf("%d",VALUE);}')
            flags=['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))]
            report=benchmark_programs(source,[],[],flags=flags,candidate_flags=flags+['-DVALUE=2'],repetitions=3,warmups=0)
            self.assertFalse(report['stdout_equal'])
            self.assertIn('-DVALUE=2',report['variants'][1]['build_argv'])
            self.assertNotIn('-DVALUE=2',report['variants'][0]['build_argv'])
