import os
import sys
import tempfile
import unittest
import threading
import time
import subprocess
import re
from unittest.mock import patch

from dsp_lab.terminal import PtySession


@unittest.skipUnless(os.name == 'posix', 'POSIX PTY required')
class TerminalTests(unittest.TestCase):
    def session(self, code, directory, **kwargs):
        return PtySession([sys.executable, '-u', '-c', code], cwd=directory,
                          env={'PATH':os.defpath, 'LANG':'C', 'TERM':'xterm'}, fresh_worker=True, **kwargs)

    def test_fresh_chunks_echo_and_cleanup(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.session("print('READY');\nfor line in __import__('sys').stdin: print('RESULT:'+line.strip())", directory) as child:
                first = child.read_until_quiet(timeout=2, quiet=.05)
                self.assertIn(b'READY', first.data)
                child.send_line('alpha')
                second = child.read_until_quiet(timeout=2, quiet=.05)
                self.assertIn(b'RESULT:alpha', second.data)
                self.assertNotIn(b'READY', second.data)
                self.assertEqual(bytes(child.transcript), first.data + second.data)
                pid, fd = child.pid, child.fd
            child.close()
            self.assertTrue(child.cleanup_complete)
            with self.assertRaises(ChildProcessError): os.waitpid(pid, os.WNOHANG)
            with self.assertRaises(OSError): os.fstat(fd)

    def test_silent_timeout_and_eof_are_distinct(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.session('import time;time.sleep(10)', directory) as child:
                result = child.read_until_quiet(timeout=.08, quiet=.02)
                self.assertTrue(result.timed_out)
                self.assertFalse(result.eof)
                self.assertEqual(result.data, b'')
                result = child.read_until_quiet(timeout=.2, quiet=.02, require_output=False)
                self.assertFalse(result.timed_out)
                self.assertEqual(result.data, b'')
            with self.session("print('DONE')", directory) as child:
                result = child.read_until_quiet(timeout=2, quiet=.1)
                self.assertTrue(result.eof)
                self.assertFalse(result.timed_out)
                self.assertIn(b'DONE', result.data)

    def test_overflow_is_bounded_and_context_reaps(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(BufferError):
                with self.session("print('x'*5000);__import__('time').sleep(10)", directory,
                                  max_output_bytes=80) as child:
                    child.read_until_quiet(timeout=2, quiet=.05)
            self.assertEqual(len(child.transcript), 80)
            self.assertTrue(child.closed)

    def test_dimensions_and_forced_shutdown(self):
        with tempfile.TemporaryDirectory() as directory:
            code = "import os,signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);print(os.get_terminal_size());time.sleep(10)"
            with self.session(code, directory, rows=27, columns=113) as child:
                result = child.read_until_quiet(timeout=2, quiet=.05)
                self.assertIn(b'columns=113', result.data)
                self.assertIn(b'lines=27', result.data)
            self.assertEqual(child.returncode, -9)

    def test_failures_and_input_validation(self):
        with tempfile.TemporaryDirectory() as directory:
            for argv in ([], [''], 'not-an-argv'):
                with self.assertRaises(ValueError): PtySession(argv, cwd=directory, env={}, fresh_worker=True)
            with self.session('import time;time.sleep(10)', directory) as child:
                for value in ('two\ncommands', 'two\rcommands', 'x'*4096):
                    with self.assertRaises(ValueError): child.send_line(value)
                for timeout, quiet in ((0, 1), (1, 2), (float('nan'), .1)):
                    with self.assertRaises(ValueError): child.read_until_quiet(timeout=timeout, quiet=quiet)
            with self.assertRaises(RuntimeError): child.send_line('late')
            with PtySession(['/nonexistent/dsp-lab-test-executable'], cwd=directory, env={}, fresh_worker=True) as child:
                started = time.monotonic()
                result = child.read_until_quiet(timeout=2, quiet=.1)
                elapsed = time.monotonic() - started
            diagnostic = {'raw': result.data, 'eof': result.eof,
                          'timed_out': result.timed_out, 'read_seconds': elapsed,
                          'returncode_after_cleanup': child.returncode,
                          'closed': child.closed, 'cleanup_complete': child.cleanup_complete}
            self.assertIn(b'PTY exec failed:', result.data, diagnostic)
            self.assertEqual(child.returncode, 127, diagnostic)


    def test_live_child_permission_failure_allows_retry(self):
        with tempfile.TemporaryDirectory() as directory:
            child = self.session("import signal,time;signal.signal(signal.SIGHUP,signal.SIG_IGN);print('READY');time.sleep(30)", directory)
            try:
                self.assertIn(b'READY', child.read_until_quiet(timeout=2, quiet=.05).data)
                with patch('dsp_lab.terminal.os.killpg', side_effect=PermissionError('synthetic live-child denial')):
                    with self.assertRaises(PermissionError): child.close()
                self.assertTrue(child.closed)
                self.assertFalse(child.cleanup_complete)
                self.assertIsNone(child.returncode)
                with self.assertRaises(RuntimeError): child.send_line('closed')
                # A failed first close must not make retry close a reused FD.
                fd = os.open(os.devnull, os.O_RDONLY)
                try:
                    child.close()
                    os.fstat(fd)
                finally: os.close(fd)
                self.assertTrue(child.cleanup_complete)
                with self.assertRaises(ChildProcessError): os.waitpid(child.pid, os.WNOHANG)
            finally:
                if not child.cleanup_complete: child.close()

    def test_exited_leader_live_descendant_permission_failure(self):
        with tempfile.TemporaryDirectory() as directory:
            code = "import os,signal,time;signal.signal(signal.SIGTERM,signal.SIG_IGN);signal.signal(signal.SIGHUP,signal.SIG_IGN);kid=os.fork();\nif kid==0: time.sleep(30)\nelse: print('GRANDCHILD',kid,flush=True);os._exit(0)"
            child = self.session(code, directory)
            try:
                response = child.read_until_quiet(timeout=3, quiet=.1).data
                grandchild = int(re.search(rb'GRANDCHILD (\d+)', response).group(1))
                # The leader really exited; the separate descendant still owns
                # the terminal and ignores TERM. It is not an empty zombie group.
                time.sleep(.05)
                with patch('dsp_lab.terminal.os.killpg', side_effect=PermissionError('synthetic descendant denial')):
                    with self.assertRaises(PermissionError): child.close()
                self.assertEqual(child.returncode, 0)
                self.assertTrue(child.closed)
                self.assertFalse(child.cleanup_complete)
                child.close()
                self.assertTrue(child.cleanup_complete)
                deadline = time.monotonic() + 3
                while True:
                    result = subprocess.run(['ps','-o','stat=','-p',str(grandchild)], capture_output=True, text=True, timeout=2)
                    state = result.stdout.strip()
                    if not state or state.startswith('Z'): break
                    if time.monotonic() >= deadline: self.fail('Live owned descendant survived cleanup: '+state)
                    time.sleep(.02)
            finally:
                if not child.cleanup_complete: child.close()

    def test_fresh_worker_attestation_and_observable_thread_guard(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(ValueError):
                PtySession([sys.executable], cwd=directory, env={}, fresh_worker=False)
            finish = threading.Event()
            worker = threading.Thread(target=finish.wait)
            worker.start()
            try:
                with self.assertRaisesRegex(RuntimeError, 'Active Python threads'):
                    self.session("print('must not fork')", directory)
            finally:
                finish.set();worker.join(timeout=2)
            self.assertFalse(worker.is_alive())


if __name__ == '__main__': unittest.main()
