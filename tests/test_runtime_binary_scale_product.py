"""Prepared normal-domain binary product contracts, not throughput measurements."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class BinaryScaleProductContracts(unittest.TestCase):
    def test_kernel_and_complete_example(self):
        root=Path(__file__).resolve().parents[1]
        for source in (root/'tests/cpp/runtime_binary_scale_product_test.cpp',root/'examples/cpp_binary_scale_product.cpp'):
            for contraction in ('off','fast'):
                with self.subTest(source=source.name,contraction=contraction), tempfile.TemporaryDirectory() as tmp:
                    binary=Path(tmp)/'binary-product'
                    args=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-fno-fast-math','-ffp-contract='+contraction,*shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),str(source),'-o',str(binary)]
                    p=subprocess.run(args,capture_output=True,text=True,timeout=120)
                    self.assertEqual(p.returncode,0,p.stdout+p.stderr)
                    p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=180)
                    self.assertEqual(p.returncode,0,p.stdout+p.stderr)
if __name__=='__main__':unittest.main()
