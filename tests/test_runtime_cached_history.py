"""Optional cached FIR history and borrowed coordinate-view contracts."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class CachedHistoryRuntime(unittest.TestCase):
    def compile_run(self,source,contraction='off'):
        with tempfile.TemporaryDirectory(prefix='cached history runtime ') as folder:
            binary=Path(folder)/'contracts'
            result=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2',
                '-fno-fast-math','-ffp-contract='+contraction,'-Wall','-Wextra','-Werror','-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),str(source),'-o',str(binary)],
                capture_output=True,text=True,timeout=120)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            result=subprocess.run([str(binary)],capture_output=True,text=True,timeout=120)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def test_history_kernels_export_epochs_transactions_and_view(self):
        for name in ('runtime_cached_chebyshev_double_test','runtime_cached_chebyshev_float_test',
                     'runtime_cached_chebyshev_contracts','runtime_sinc_coordinate_view_test'):
            for contraction in ('off','fast'):
                with self.subTest(test=name,contraction=contraction):
                    self.compile_run(Path(__file__).parent/'cpp'/(name+'.cpp'),contraction)

    def test_documented_example(self):
        self.compile_run(Path(__file__).resolve().parents[1]/'examples/cpp_cached_chebyshev_history.cpp')

if __name__=='__main__':unittest.main()
