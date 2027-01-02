"""Optional POSIX PTY transport for externally supplied interactive tools."""
from dataclasses import dataclass
import errno
import math
import os
import select
import signal
import threading
import time


@dataclass(frozen=True)
class PtyRead:
    """One fresh raw output chunk; timeout/EOF never imply protocol success."""
    data: bytes
    eof: bool
    timed_out: bool


class PtySession:
    """Own a POSIX child and PTY, with explicit argv/cwd/environment.

    Call only from a fresh dedicated single-threaded worker process, attested
    explicitly with ``fresh_worker=True``. The active Python-thread guard only
    rejects observable violations; it cannot detect native/ObjC/BLAS threads or
    prove fork safety. Do not call from a threaded application. No shell is used.
    ``env`` replaces, rather than updates, the child
    environment. Bytes are preserved, including terminal echoes/ANSI controls.
    The cumulative transcript is bounded by ``max_output_bytes``; overflow
    raises ``BufferError``. Use as a context manager to terminate/reap the child
    process group and close the PTY. A denied signal closes the FD but leaves
    ``cleanup_complete=False`` and raises; retry ``close()`` after restoring
    permission or recover the owned process externally. No installation,
    runtime discovery, readiness detection or application protocol is implied.
    POSIX-only imports are lazy so importing DSP Lab works on other platforms.
    """
    def __init__(self, argv, *, cwd, env, fresh_worker, max_output_bytes=4 * 1024 * 1024,
                 rows=40, columns=160):
        if fresh_worker is not True:
            raise ValueError('A fresh dedicated single-threaded worker is required')
        if threading.active_count() != 1:
            raise RuntimeError('Active Python threads violate the fresh-worker precondition')
        if isinstance(argv, (str, bytes)) or not argv or any(not isinstance(x, str) or not x or '\0' in x for x in argv):
            raise ValueError('Expected nonempty argv strings')
        if any(not isinstance(x, int) or not 1 <= x <= 1000 for x in (rows, columns)):
            raise ValueError('Expected terminal dimensions from 1 to 1000 cells')
        if not isinstance(max_output_bytes, int) or max_output_bytes <= 0:
            raise ValueError('Expected positive output byte budget')
        if not os.path.isdir(cwd):
            raise ValueError('Expected existing working directory')
        if not isinstance(env, dict) or any(not isinstance(k, str) or not isinstance(v, str)
                                          or '\0' in k + v or '=' in k for k, v in env.items()):
            raise ValueError('Expected explicit string environment')
        # Complete imports/argument preparation in the parent. This does not
        # relax the fresh-worker precondition on Darwin or other platforms.
        import fcntl
        import struct
        import termios
        import pty
        child_argv = tuple(argv)
        child_env = dict(env)
        child_cwd = os.fspath(cwd)
        dimensions = struct.pack('HHHH', rows, columns, 0, 0)
        pid, fd = pty.fork()
        if pid == 0:
            try:
                fcntl.ioctl(0, termios.TIOCSWINSZ, dimensions)
                os.chdir(child_cwd)
                os.execvpe(child_argv[0], child_argv, child_env)
            except BaseException as error:
                os.write(2, ('PTY exec failed: ' + str(error) + '\n').encode('utf-8', 'replace'))
                os._exit(127)
        self.pid, self.fd = pid, fd
        self.transcript = bytearray()
        self.max_output_bytes = max_output_bytes
        self.returncode = None
        self.closed = False
        self.cleanup_complete = False
        self.eof = False

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def send_line(self, command):
        """Write one UTF-8 command plus CR; reject embedded command separators."""
        if self.closed or self.eof:
            raise RuntimeError('PTY is closed')
        if not isinstance(command, str) or any(c in command for c in '\r\n\0'):
            raise ValueError('Expected a single command line')
        payload = memoryview(command.encode('utf-8') + b'\r')
        if len(payload) > 4096:
            raise ValueError('Command exceeds 4096-byte terminal line budget')
        while payload:
            payload = payload[os.write(self.fd, payload):]

    def read_until_quiet(self, *, timeout, quiet, require_output=True):
        """Read fresh bytes until quiet seconds, EOF or timeout seconds.

        Both durations must be finite positive seconds and quiet <= timeout.
        With require_output=True, initial silence waits until timeout. A quiet
        return is only a transport observation: consumers must validate fresh
        command responses and exact readback before interpreting a tool result.
        On timeout partial bytes remain in both result and transcript.
        """
        if self.closed:
            raise RuntimeError('PTY is closed')
        if any(not isinstance(x, (int, float)) or not math.isfinite(x) or x <= 0
               for x in (timeout, quiet)) or quiet > timeout:
            raise ValueError('Expected 0 < quiet <= timeout in finite seconds')
        start = last = time.monotonic()
        fresh = bytearray()
        while not self.eof:
            now = time.monotonic()
            if (fresh or not require_output) and now - last >= quiet:
                return PtyRead(bytes(fresh), False, False)
            if now - start >= timeout:
                return PtyRead(bytes(fresh), False, True)
            wait = min(timeout - (now - start), quiet if not fresh and require_output
                       else max(0, quiet - (now - last)))
            if not select.select([self.fd], [], [], wait)[0]:
                continue
            try:
                chunk = os.read(self.fd, 65536)
            except OSError as error:
                if error.errno != errno.EIO:
                    raise
                chunk = b''
            if not chunk:
                self.eof = True
                break
            remaining = self.max_output_bytes - len(self.transcript)
            self.transcript.extend(chunk[:remaining])
            fresh.extend(chunk[:remaining])
            if len(chunk) > remaining:
                raise BufferError('PTY cumulative output budget exceeded')
            last = time.monotonic()
        return PtyRead(bytes(fresh), True, False)

    def close(self):
        """Terminate/reap the owned child group and close FD; denied cleanup retries.

        ``closed`` describes only the terminal FD. ``cleanup_complete`` becomes
        true only after group signals were accepted (or the group was absent)
        and the owned leader was reaped. Grandchildren cannot be reaped by this
        process. Permission failures remain visible and leave completion false;
        a subsequent close retries cleanup without closing an FD twice.
        """
        if self.cleanup_complete:
            return

        def reap(block=False):
            if self.returncode is None:
                pid, status = os.waitpid(self.pid, 0 if block else os.WNOHANG)
                if pid:
                    self.returncode = os.waitstatus_to_exitcode(status)

        def signal_group(number):
            try:
                os.killpg(self.pid, number)
            except ProcessLookupError:
                pass
            except PermissionError:
                # Darwin returns EPERM for an otherwise empty group whose
                # exited leader is still a zombie. Reap it, then retry. A
                # permission error for a live child remains a real failure.
                reap()
                if self.returncode is None:
                    raise
                try:
                    os.killpg(self.pid, number)
                except ProcessLookupError:
                    pass

        try:
            reap()
            signal_group(signal.SIGTERM)
            deadline = time.monotonic() + 1
            while self.returncode is None and time.monotonic() < deadline:
                reap()
                if self.returncode is None:
                    time.sleep(0.01)
            signal_group(signal.SIGKILL)
            reap(block=True)
            self.cleanup_complete = True
        finally:
            if not self.closed:
                self.closed = True
                os.close(self.fd)
