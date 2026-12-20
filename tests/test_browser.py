"""Browser lifecycle and failure tests without Chrome or a network connection."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from dsp_lab.browser import BrowserCheckFailed, browser_check


class BrowserTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.html = self.root/'preview.html'
        self.html.write_text('<html><body>Preview</body></html>')

    def executable(self, name, code):
        path = self.root/name
        path.write_text('#!/usr/bin/env python3\n'+code)
        path.chmod(0o755)
        return path

    def fake_browser(self):
        return self.executable('browser', '''import os,sys,time
from pathlib import Path
profile=Path(next(v.split('=',1)[1] for v in sys.argv if v.startswith('--user-data-dir=')))
(profile/'DevToolsActivePort').write_text('9222\\n/devtools/browser/test\\n')
Path(%r).write_text(str(os.getpid()))
time.sleep(60)
''' % str(self.root/'browser.pid'))

    def fake_node(self, body):
        return self.executable('node', '''import sys,json,time
from pathlib import Path
if sys.argv[1]=='--version': print('v22.0.0');sys.exit(0)
config=json.loads(Path(sys.argv[2]).read_text())
''' + body)

    def test_never_overwrites_existing_output(self):
        out=self.root/'output';out.mkdir();(out/'keep').write_text('original')
        with self.assertRaises(FileExistsError):browser_check(self.html,out)
        self.assertEqual((out/'keep').read_text(),'original')

    def test_invalid_inputs_fail_before_browser_launch(self):
        for options in ({'viewport':(0,10)}, {'viewport':(True,10)}, {'timeout':0},
                        {'timeout':float('nan')}, {'timeout':'bad'}, {'metadata':{'x':float('nan')}}):
            with self.subTest(options=options), self.assertRaises(ValueError):
                browser_check(self.html,self.root/'output',**options)
        self.assertFalse((self.root/'output').exists())

    def test_missing_browser_leaves_diagnostics_without_profile(self):
        out=self.root/'output'
        with self.assertRaises(BrowserCheckFailed) as caught:
            browser_check(self.html,out,browser=str(self.root/'missing'))
        self.assertEqual(caught.exception.output_dir,out.resolve())
        self.assertEqual(json.loads((out/'report.json').read_text())['status'],'failed')
        self.assertEqual(list(out.glob('browser-profile-*')),[])

    @unittest.skipIf(os.name=='nt','POSIX executable fixture')
    def test_suite_timeout_stops_owned_browser_and_removes_profile(self):
        out=self.root/'output'
        with self.assertRaises(BrowserCheckFailed):
            browser_check(self.html,out,browser=self.fake_browser(),node=self.fake_node('time.sleep(60)\n'),timeout=.1)
        pid=int((self.root/'browser.pid').read_text())
        with self.assertRaises(ProcessLookupError):os.kill(pid,0)
        self.assertEqual(list(out.glob('browser-profile-*')),[])
        self.assertEqual(json.loads((out/'report.json').read_text())['status'],'failed')

    @unittest.skipIf(os.name=='nt','POSIX executable fixture')
    def test_failed_check_retains_named_result_and_cleans_browser(self):
        body="""Path(config['output'],'checks.json').write_text(json.dumps({'status':'failed','error':'wrong preset','checks':[{'name':'preset','status':'failed'}]}))
sys.exit(1)
"""
        out=self.root/'output'
        with self.assertRaisesRegex(BrowserCheckFailed,'wrong preset'):
            browser_check(self.html,out,browser=self.fake_browser(),node=self.fake_node(body))
        report=json.loads((out/'report.json').read_text())
        self.assertEqual(report['checks'][0]['name'],'preset')
        self.assertEqual(report['status'],'failed')
        self.assertEqual(list(out.glob('browser-profile-*')),[])

    def test_module_import_needs_no_analysis_or_host_dependencies(self):
        source=str(Path(__file__).resolve().parents[1]/'src')
        subprocess.run([sys.executable,'-S','-c',
                        'import sys;sys.path.insert(0,'+repr(source)+');import dsp_lab.browser'],check=True)

    @unittest.skipUnless(shutil.which('node'),'Node not installed')
    def test_javascript_transport_and_interactions(self):
        version=subprocess.check_output(['node','--version'],text=True)
        if int(version.lstrip('v').split('.')[0])<22:self.skipTest('Node 22+ required')
        subprocess.run(['node','--test',str(Path(__file__).with_name('test_browser_client.mjs'))],check=True)


if __name__=='__main__':unittest.main()
