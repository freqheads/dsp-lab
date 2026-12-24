import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from dsp_lab.cmsis import compile_f64,compile_f32,compile_fir,F64_SOURCES,F32_SOURCES


@unittest.skipUnless(shutil.which('cc') and shutil.which('git'),'C compiler and Git required')
class CmsisBuild(unittest.TestCase):
    def fixture(self,base,sources=F64_SOURCES):
        root=base/'fixture source';root.mkdir()
        for name in sources:
            p=root/name;p.parent.mkdir(parents=True,exist_ok=True);p.write_text('int '+p.stem+'(void){return 0;}\n')
        p=root/'Include/dsp/fixture.h';p.parent.mkdir(parents=True);p.write_text('/* fixture, not CMSIS */\n')
        (root/'LICENSE').write_text('test fixture\n')
        subprocess.run(['git','init','-q',str(root)],check=True)
        subprocess.run(['git','-C',str(root),'add','.'],check=True)
        subprocess.run(['git','-C',str(root),'-c','commit.gpgsign=false','-c','user.name=Fixture','-c','user.email=fixture@example.invalid','commit','-qm','fixture'],check=True)
        rev=subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip()
        return root,rev

    def test_explicit_flags_sources_hashes_and_fresh_output(self):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d);root,rev=self.fixture(base);output=base/'objects with spaces'
            result=compile_f64(root,output,neon=False,expected_revision=rev)
            self.assertEqual(result['status'],'PASS');self.assertEqual(len(result['objects']),4)
            self.assertEqual(result['cmsis_revision'],rev)
            self.assertNotIn('-DARM_MATH_NEON',result['defines'])
            self.assertTrue(all(p['returncode']==0 for p in result['commands']))
            self.assertTrue(all(Path(p['path']).is_file() for p in result['objects']))
            self.assertEqual(json.loads((output/'build.json').read_text()),result)
            with self.assertRaises(FileExistsError):compile_f64(root,output,expected_revision=rev)
            with self.assertRaises(ValueError):compile_f64(root,base/'badrev',expected_revision='0'*40)
            self.assertFalse((base/'badrev').exists())

    def test_failed_build_retains_diagnostics_and_never_changes_sources(self):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d);root,rev=self.fixture(base);output=base/'failed'
            with self.assertRaises(subprocess.CalledProcessError):compile_f64(root,output,flags=('-not-a-valid-c-compiler-flag',),expected_revision=rev)
            report=json.loads((output/'build.json').read_text())
            self.assertEqual(report['status'],'FAIL');self.assertTrue(report['commands'][0]['diagnostics'])
            self.assertFalse(subprocess.check_output(['git','-C',str(root),'status','--porcelain'],text=True))
            for bad in [('compiler','cc'),('flags','-O2')]:
                with self.subTest(bad=bad):
                    with self.assertRaises(ValueError):compile_f64(root,base/'bad',**{bad[0]:bad[1]})

    def test_timeout_retains_failed_command(self):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d);root,rev=self.fixture(base)
            sleeper=base/'compiler.py';sleeper.write_text('import time\ntime.sleep(10)\n')
            output=base/'timed-out'
            with self.assertRaises(subprocess.TimeoutExpired):
                compile_f64(root,output,compiler=(sys.executable,str(sleeper)),timeout=.05,expected_revision=rev)
            report=json.loads((output/'build.json').read_text())
            self.assertEqual(report['status'],'FAIL')
            self.assertTrue(report['commands'][0]['timed_out'])
            self.assertFalse(report['objects'])

    def test_f32_and_invalid_precision(self):
        with tempfile.TemporaryDirectory() as d:
            base=Path(d);root,rev=self.fixture(base,F32_SOURCES)
            result=compile_f32(root,base/'f32',expected_revision=rev)
            self.assertEqual(result['sample_type'],'f32')
            self.assertEqual(len(result['objects']),4)
            self.assertTrue(all('f32' in obj['path'] for obj in result['objects']))
            with self.assertRaises(ValueError):
                compile_fir(root,base/'bad',sample_type='f16')
            with self.assertRaises(ValueError):
                compile_f32(root,base/'bad-revision',expected_revision='0'*40)
