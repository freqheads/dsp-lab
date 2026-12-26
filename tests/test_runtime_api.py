"""Shared runtime contracts, isolated native comparison and builder integration."""
import os
import hashlib
from unittest import mock
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile
import unittest
from dsp_lab.cpp import get_include, include_flags, compare_programs, compare_git_revision, run_mpc_build, runtime_mounts

@unittest.skipUnless(shutil.which(os.environ.get('CXX','c++')), 'C++17 compiler unavailable')
class RuntimeAPI(unittest.TestCase):
    def test_native_contracts(self):
        source=Path(__file__).parent/'cpp/runtime_test.cpp'
        with tempfile.TemporaryDirectory() as d:
            binary=Path(d)/'test'
            compiled=subprocess.run([os.environ.get('CXX','c++'),'-std=c++17','-O2','-ffp-contract=off',
                            '-Wall','-Wextra','-Werror','-pedantic',
                            *shlex.split(os.environ.get('CXXFLAGS','')),*include_flags(),str(source),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(compiled.returncode,0,compiled.stdout+compiled.stderr)
            result=subprocess.run([str(binary)],check=True,capture_output=True,text=True)
            self.assertIn('runtime contracts passed',result.stdout)

    def test_coordinate_policy_view_public_compile_contract(self):
        source = Path(__file__).parent / 'cpp/runtime_coordinate_view_api_test.cpp'
        with tempfile.TemporaryDirectory(prefix='coordinate view API ') as folder:
            compiled = subprocess.run([
                os.environ.get('CXX', 'c++'), '-std=c++17',
                '-Wall', '-Wextra', '-Werror', '-pedantic',
                *shlex.split(os.environ.get('CXXFLAGS', '')), *include_flags(),
                '-c', str(source), '-o', str(Path(folder) / 'contract.o')
            ], capture_output=True, text=True, timeout=120)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)

    def test_comparison_detects_change_and_preserves_sources(self):
        with tempfile.TemporaryDirectory(prefix='cpp probes with spaces ') as d:
            root=Path(d);a=root/'before';b=root/'after';a.mkdir();b.mkdir()
            source=root/'probe.cpp';source.write_text('#include "value.hpp"\n#include <cstdio>\nint main(){std::printf("%d",VALUE);}')
            (a/'value.hpp').write_text('#define VALUE 1\n');(b/'value.hpp').write_text('#define VALUE 2\n')
            kwargs={'flags':['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))]}
            same=compare_programs(source,[a],[a],**kwargs)
            changed=compare_programs(source,[a],[b],**kwargs)
            self.assertTrue(same['equal']);self.assertFalse(changed['equal']);self.assertEqual(changed['first_differing_byte'],0)
            self.assertEqual(changed['variants'][0]['bytes'],1)
            for report in [same,changed]:
                for variant in report['variants']:
                    self.assertFalse(Path(variant['build_argv'][-1]).exists())
            source.write_text('#error intentional failure\n')
            with self.assertRaises(subprocess.CalledProcessError):compare_programs(source,[a],[b],**kwargs)
            self.assertEqual((a/'value.hpp').read_text(),'#define VALUE 1\n')

    def test_comparison_hashes_actual_binaries_before_cleanup(self):
        from dsp_lab.provenance import sha256
        captured=[]
        def observe(path):
            path=Path(path)
            if path.name=='probe':
                self.assertTrue(path.is_file())
                self.assertFalse((path.parent/'executed').exists())
                captured.append(hashlib.sha256(path.read_bytes()).hexdigest())
            return sha256(path)
        with tempfile.TemporaryDirectory(prefix='binary provenance ') as directory:
            source=Path(directory)/'probe.cpp'
            source.write_text('#include <cstdio>\n#ifndef VALUE\n#define VALUE 1\n#endif\nint main(){if(auto* marker=std::fopen("executed","wb"))std::fclose(marker);std::printf("%d",VALUE);}')
            flags=['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))]
            with mock.patch('dsp_lab.provenance.sha256',side_effect=observe):
                report=compare_programs(source,[],[],flags=flags,candidate_flags=flags+['-DVALUE=2'])
            self.assertFalse(report['equal'])
            self.assertEqual(len(captured),2)
            self.assertEqual([row['binary_sha256'] for row in report['variants']],captured)
            self.assertNotEqual(captured[0],captured[1])
            self.assertTrue(all(not Path(row['build_argv'][-1]).exists() for row in report['variants']))

    def test_builder_keeps_sdk_unchanged_and_passes_tokenized_flags(self):
        with tempfile.TemporaryDirectory(prefix='sdk with spaces ') as d:
            root=Path(d);(root/'tools').mkdir();path=root/'tools/build.py'
            content="COMMON_FLAGS=['-std=c++17']\ndef main(args): return COMMON_FLAGS,args\n";path.write_text(content)
            flags,args=run_mpc_build(root,['project with spaces','--target','native'],extra_flags=['-ffp-contract=off'])
            self.assertIn('-I'+str(get_include()),flags);self.assertEqual(args[0],'project with spaces')
            self.assertEqual(flags[-1],'-ffp-contract=off');self.assertEqual(path.read_text(),content)
            self.assertFalse((root/'tools/__pycache__').exists())
            path.write_text("COMMON_FLAGS=['-Ofast']\ndef main(args): pass\n")
            with self.assertRaises(ValueError):run_mpc_build(root,[])

    def test_git_reference_exports_source_without_changing_checkout(self):
        with tempfile.TemporaryDirectory(prefix='runtime git source ') as d:
            root=Path(d)
            def git(*args):
                return subprocess.check_output(['git','-C',str(root),*args],text=True).strip()
            git('init','-q');git('config','user.name','Runtime test');git('config','user.email','test@example.invalid')
            (root/'include').mkdir();header=root/'include/value.hpp';header.write_text('#define VALUE 1\n')
            git('add','include/value.hpp');git('-c','commit.gpgsign=false','commit','-qm','baseline')
            revision=git('rev-parse','HEAD');header.write_text('#define VALUE 2\n')
            source=root/'probe.cpp';source.write_text('#include "value.hpp"\n#include <cstdio>\nint main(){std::printf("%d",VALUE);}')
            kwargs={'flags':['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))]}
            report=compare_git_revision(source,root,revision,**kwargs)
            self.assertFalse(report['equal']);self.assertEqual(report['reference_commit'],revision)
            self.assertEqual(git('rev-parse','HEAD'),revision)
            self.assertEqual(header.read_text(),'#define VALUE 2\n')
            self.assertNotEqual(report['reference_sources_sha256'],report['candidate_sources_sha256'])
            with self.assertRaises(ValueError):compare_git_revision(source,root,revision,include_subdirs=['../escape'],**kwargs)

    def test_container_mounts_preserve_nested_translation_and_input(self):
        original=[('/sdk','/sdk')]
        mapped=runtime_mounts(original)
        self.assertEqual(original,[('/sdk','/sdk')])
        self.assertIn((str(get_include().resolve()),'/dsp-lab-include'),mapped)
        self.assertEqual(runtime_mounts(mapped),mapped)
        self.assertEqual([len(p[0]) for p in mapped],sorted((len(p[0]) for p in mapped),reverse=True))

    def test_variant_compile_flags_are_explicit_and_effective(self):
        with tempfile.TemporaryDirectory(prefix='variant flags ') as d:
            source=Path(d)/'probe.cpp'
            source.write_text('#include <cstdio>\n#ifndef VALUE\n#define VALUE 1\n#endif\nint main(){std::printf("%d",VALUE);}')
            flags=['-std=c++17',*shlex.split(os.environ.get('CXXFLAGS',''))]
            result=compare_programs(source,[],[],flags=flags,candidate_flags=flags+['-DVALUE=2'])
            self.assertFalse(result['equal'])
            self.assertNotIn('-DVALUE=2',result['variants'][0]['build_argv'])
            self.assertIn('-DVALUE=2',result['variants'][1]['build_argv'])

    def test_release_optimization_is_applied_last_without_mutating_sdk(self):
        with tempfile.TemporaryDirectory(prefix='sdk optimization ') as d:
            root=Path(d);(root/'tools').mkdir();path=root/'tools/build.py'
            source="""from types import SimpleNamespace
COMMON_FLAGS=['-std=c++17']
class Builder:
 def __init__(self,debug=False): self.args=SimpleNamespace(debug=debug)
 def common_flags(self): return COMMON_FLAGS+['-O0' if self.args.debug else '-O2']
def main(args): return Builder('--debug' in args).common_flags()
"""
            path.write_text(source)
            self.assertEqual(run_mpc_build(root,[])[-1],'-O2')
            flags=run_mpc_build(root,[],optimization='O3',extra_flags=['-ffp-contract=off'])
            self.assertEqual(flags[-1],'-O3');self.assertNotIn('-O2',flags)
            self.assertIn('-ffp-contract=off',flags)
            self.assertEqual(run_mpc_build(root,['--debug'],optimization='O3')[-1],'-O0')
            self.assertEqual(path.read_text(),source)
            with self.assertRaises(ValueError):run_mpc_build(root,[],optimization='Ofast')
            path.write_text("COMMON_FLAGS=[]\ndef main(args): return 0\n")
            with self.assertRaises(ValueError):run_mpc_build(root,[],optimization='O3')

    def test_target_objects_and_flags_do_not_leak_after_success_or_failure(self):
        with tempfile.TemporaryDirectory(prefix='sdk target flags ') as d:
            root=Path(d);(root/'tools').mkdir();path=root/'tools/build.py'
            source="""COMMON_FLAGS=['-std=c++17']
class Builder:
 def common_flags(self): return list(COMMON_FLAGS)
 def build_native(self, output): return self.common_flags()
 def build_arm(self, target, output):
  if output=='fail': raise RuntimeError('fixture build failure')
  return self.common_flags()
def main(args):
 b=Builder();result=[b.build_native('out'),b.build_arm('arm64','out'),b.build_arm('arm32','out')]
 try: b.build_arm('arm64','fail')
 except RuntimeError: pass
 return result+[b.common_flags()]
"""
            path.write_text(source)
            policy={'native':['native kernel.o'],'arm64':['arm64 kernel.o','-DNEON=1']}
            native,arm64,arm32,after=run_mpc_build(root,[],target_flags=policy)
            self.assertIn('native kernel.o',native);self.assertNotIn('arm64 kernel.o',native)
            self.assertIn('arm64 kernel.o',arm64);self.assertNotIn('native kernel.o',arm64)
            self.assertNotIn('native kernel.o',arm32);self.assertNotIn('arm64 kernel.o',arm32)
            self.assertEqual(arm32,after);self.assertEqual(policy['native'],['native kernel.o'])
            self.assertEqual(path.read_text(),source)
            for bad in [{'armv7':['x']},{'native':'-O2'},{'native':['-ffast-math']},{'native':[1]}]:
                with self.assertRaises(ValueError):run_mpc_build(root,[],target_flags=bad)
