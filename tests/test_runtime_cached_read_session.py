"""Optional cache session scope and complete original-fallback example."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class CachedReadSessionContracts(unittest.TestCase):
    def compile(self,source,binary,contraction='off'):
        return subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-pedantic','-fno-fast-math','-ffp-contract='+contraction,*shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),str(source),'-o',str(binary)],capture_output=True,text=True,timeout=120)
    def test_paired_view_numerical_lifecycle_and_allocation_contracts(self):
        source=Path(__file__).parent/'cpp/runtime_paired_cache_view_test.cpp'
        for contraction in ('off','fast'):
            with self.subTest(contraction=contraction),tempfile.TemporaryDirectory() as tmp:
                binary=Path(tmp)/'paired-view';p=self.compile(source,binary,contraction)
                self.assertEqual(p.returncode,0,p.stdout+p.stderr)
                p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=120)
                self.assertEqual(p.returncode,0,p.stdout+p.stderr)
    def test_paired_view_complete_example(self):
        source=Path(__file__).resolve().parents[1]/'examples/cpp_paired_cache_view.cpp'
        for contraction in ('off','fast'):
            with self.subTest(contraction=contraction),tempfile.TemporaryDirectory() as tmp:
                binary=Path(tmp)/'paired-view-example';p=self.compile(source,binary,contraction)
                self.assertEqual(p.returncode,0,p.stdout+p.stderr)
                p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=120)
                self.assertEqual(p.returncode,0,p.stdout+p.stderr)
    def test_contracts_and_complete_example(self):
        root=Path(__file__).resolve().parents[1]
        for name in ('tests/cpp/runtime_cached_read_session_test.cpp','examples/cpp_cached_read_session.cpp'):
            with self.subTest(source=name),tempfile.TemporaryDirectory() as tmp:
                binary=Path(tmp)/'session';p=self.compile(root/name,binary);self.assertEqual(p.returncode,0,p.stdout+p.stderr)
                p=subprocess.run([str(binary)],capture_output=True,text=True,timeout=120);self.assertEqual(p.returncode,0,p.stdout+p.stderr)
    def test_rvalue_and_signed_epoch_rejected(self):
        programs=[('temporary cache','using C=rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma>; int main(){C::Histories h{};auto bad=C{}.beginReadSession(h);(void)bad;}','deleted'),('signed epoch','rt::CachedChebyshevHistory<9,rt::CachedChebyshevPrecision::doubleFma,rt::CachedChebyshevBackend::portableFma,2,64,1024,1024,unsigned long long,int> bad;int main(){}','Unsigned session epoch required')]
        for name,code,expected in programs:
            with self.subTest(case=name),tempfile.TemporaryDirectory() as tmp:
                source=Path(tmp)/'bad.cpp';source.write_text('#include <dsp_lab/runtime_cached_chebyshev_history.hpp>\nnamespace rt=dsp_lab::runtime;\n'+code)
                p=self.compile(source,Path(tmp)/'bad');self.assertNotEqual(p.returncode,0);self.assertIn(expected,p.stderr)
if __name__=='__main__':unittest.main()
