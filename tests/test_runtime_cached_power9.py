"""Opt-in degree-nine power-cache contracts and ordinary include-context parity."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class CachedPower9Contracts(unittest.TestCase):
    def compile(self, source, binary, contraction, extra=()):
        result=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2',
            '-Wall','-Wextra','-Werror','-pedantic','-fno-fast-math',
            '-ffp-contract='+contraction,*shlex.split(os.environ.get('CXXFLAGS','')),
            *extra,*include_flags(),str(source),'-o',str(binary)],
            capture_output=True,text=True,timeout=120)
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)

    def run_native(self, binary, *args):
        result=subprocess.run([str(binary),*map(str,args)],capture_output=True,text=True,timeout=120)
        self.assertEqual(result.returncode,0,result.stdout+result.stderr)
        return result

    def test_numerical_lifecycle_setup_and_complete_fallback(self):
        root=Path(__file__).resolve().parents[1]
        names=('tests/cpp/runtime_cached_power9_test.cpp',
               'tests/cpp/runtime_cached_power9_fallback_test.cpp',
               'examples/cpp_cached_power9_history.cpp')
        for contraction in ('off','fast'):
            for name in names:
                with self.subTest(contraction=contraction,source=name),tempfile.TemporaryDirectory() as tmp:
                    binary=Path(tmp)/'contract'
                    self.compile(root/name,binary,contraction)
                    self.run_native(binary)

    def test_ordinary_records_unchanged_by_power_header_include_context(self):
        # This tests current ordinary-cache include context, not a frozen
        # historical-source or cross-platform equivalence claim.
        source=Path(__file__).parent/'cpp/runtime_cached_power9_default_records.cpp'
        for contraction in ('off','fast'):
            with self.subTest(contraction=contraction),tempfile.TemporaryDirectory() as tmp:
                folder=Path(tmp)
                for include in (0,1):
                    binary=folder/f'capture{include}'
                    self.compile(source,binary,contraction,
                                 (f'-DDSP_LAB_TEST_INCLUDE_POWER={include}',))
                    self.run_native(binary,folder/f'records{include}.bin')
                self.assertEqual((folder/'records0.bin').read_bytes(),
                                 (folder/'records1.bin').read_bytes())

    def test_invalid_lifetimes_and_template_policies_rejected(self):
        programs=(
            ('rvalue','using C=rt::CachedPower9History<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma>;int main(){C::Histories h{};auto bad=C{}.beginReadSession(h);(void)bad;}','deleted'),
            ('signed-session-epoch','rt::CachedPower9History<rt::CachedPower9Evaluation::hornerFma,rt::CachedChebyshevBackend::portableFma,4,16,32,unsigned long long,int> bad;int main(){}','Unsigned session epoch required'),
            ('invalid-evaluation','rt::CachedPower9History<static_cast<rt::CachedPower9Evaluation>(9),rt::CachedChebyshevBackend::portableFma> bad;int main(){}','Unsupported power evaluation'),
        )
        for name,code,expected in programs:
            with self.subTest(case=name),tempfile.TemporaryDirectory() as tmp:
                source=Path(tmp)/'bad.cpp';source.write_text('#include <dsp_lab/runtime_cached_power9_history.hpp>\nnamespace rt=dsp_lab::runtime;\n'+code)
                result=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17',
                    *shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),
                    '-c',str(source),'-o',str(Path(tmp)/'bad.o')],
                    capture_output=True,text=True,timeout=120)
                self.assertNotEqual(result.returncode,0,result.stdout+result.stderr)
                self.assertIn(expected,result.stderr)

if __name__=='__main__':
    unittest.main()
