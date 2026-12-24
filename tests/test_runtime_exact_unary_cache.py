"""Exact one-entry unary cache: bit keys, lifecycle, no nonfinite caching and exp2."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import include_flags
ROOT=Path(__file__).resolve().parents[1]
@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')),'C++17 compiler unavailable')
class ExactUnaryCacheContracts(unittest.TestCase):
    def test_value_bits_lifecycle_environment_and_example(self):
        with tempfile.TemporaryDirectory(prefix='exact unary cache ') as directory:
            folder=Path(directory);outputs=[]
            flags=[os.environ.get('CXX','c++'),'-std=c++17','-O2','-fno-fast-math','-Wall','-Wextra','-Werror','-pedantic',*shlex.split(os.environ.get('CXXFLAGS','')),'-I'+str(ROOT/'src/dsp_lab/include'),*include_flags()]
            for contraction in ('compiler-default','off'):
                binary=folder/contraction
                argv=[*flags,*(['-ffp-contract=off'] if contraction=='off' else []),str(ROOT/'tests/cpp/runtime_exact_unary_cache_test.cpp'),'-o',str(binary)]
                built=subprocess.run(argv,capture_output=True,text=True,timeout=90)
                self.assertEqual(built.returncode,0,built.stdout+built.stderr)
                ran=subprocess.run([str(binary)],capture_output=True,text=True,timeout=30)
                self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
                self.assertIn('Exact unary cache contracts passed',ran.stdout)
                outputs.append(ran.stdout)
            # The controller can differ with contraction; each cached return
            # is checked against its own ordinary exp2. Fixed grid inputs have
            # no contraction-dependent generation and match across builds.
            canonical=[[line.split()[:6] for line in output.splitlines() if line.startswith('FZ ')] for output in outputs]
            self.assertEqual(*canonical)
            self.assertEqual(outputs[0].splitlines()[-1],outputs[1].splitlines()[-1])
            example=folder/'example'
            built=subprocess.run([*flags,str(ROOT/'examples/cpp_exact_unary_cache.cpp'),'-o',str(example)],capture_output=True,text=True,timeout=90)
            self.assertEqual(built.returncode,0,built.stdout+built.stderr)
            ran=subprocess.run([str(example)],capture_output=True,text=True,timeout=30)
            self.assertEqual(ran.returncode,0,ran.stdout+ran.stderr)
    def test_explicit_type_and_callable_constraints(self):
        common='#include <dsp_lab/runtime_exact_unary_cache.hpp>\n'
        invalid={
            'integer':common+'dsp_lab::runtime::ExactUnaryCache<int> x;\n',
            'extended':common+'dsp_lab::runtime::ExactUnaryCache<long double> x;\n',
            'throwing':common+'int main(){dsp_lab::runtime::ExactUnaryCache<double>x;x.evaluate(1.,[](double v){return v;});}\n',
            'wrongreturn':common+'int main(){dsp_lab::runtime::ExactUnaryCache<double>x;x.evaluate(1.,[](double v)noexcept->float{return float(v);});}\n',
        }
        with tempfile.TemporaryDirectory(prefix='exact unary constraints ') as directory:
            for name,code in invalid.items():
                source=Path(directory)/(name+'.cpp');source.write_text(code)
                p=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17',*shlex.split(os.environ.get('CXXFLAGS','')),'-I'+str(ROOT/'src/dsp_lab/include'),*include_flags(),'-fsyntax-only',str(source)],capture_output=True,text=True,timeout=60)
                self.assertNotEqual(p.returncode,0,name)
                self.assertIn('ExactUnaryCache',p.stderr)
if __name__=='__main__':unittest.main()
