"""Isolated Chrome/Chromium checks for plugin preview pages.

Browser controls and screenshots are shared mechanisms. Selectors, preset
expectations, parameter semantics and fidelity assertions belong to consumers.
This module imports only the Python standard library and DSP Lab provenance.
"""
from contextlib import contextmanager
import json
import math
import os
from pathlib import Path
import shutil
import signal
import subprocess
import tempfile
import threading
import time
from urllib.parse import urlsplit

from .provenance import sha256, toolchain, write_json


class BrowserCheckFailed(ValueError):
    """A browser launch, suite, protocol or timeout failure.

    ``output_dir`` points to the preserved diagnostics. An existing output
    directory is rejected separately by FileExistsError, before it is modified.
    """
    def __init__(self, message, output_dir):
        super().__init__(message)
        self.output_dir = Path(output_dir)


def _browser_executable(explicit):
    candidates = [str(explicit)] if explicit else [
        'google-chrome', 'chromium', 'chromium-browser', 'chrome',
        '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
        '/Applications/Chromium.app/Contents/MacOS/Chromium',
    ]
    for candidate in candidates:
        resolved = shutil.which(candidate)
        if resolved:
            return str(Path(resolved).resolve())
    raise ValueError('Chrome/Chromium not found; pass browser= or --browser')


def _target_url(target):
    text = str(target)
    if urlsplit(text).scheme in ('http', 'https', 'file'):
        return text, None
    path = Path(target).resolve(strict=True)
    if path.is_dir():
        path = (path / 'index.html').resolve(strict=True)
    if not path.is_file():
        raise ValueError('Expected an HTML file, preview directory or HTTP(S) URL')
    return path.as_uri(), path


def _stop(process):
    if process is None or process.poll() is not None:
        return
    try:
        if os.name != 'nt':
            os.killpg(process.pid, signal.SIGTERM)
        else:
            process.terminate()
    except ProcessLookupError:
        process.wait(timeout=5)
        return
    try:
        process.wait(timeout=5)
    except subprocess.TimeoutExpired:
        if os.name != 'nt':
            os.killpg(process.pid, signal.SIGKILL)
        else:
            process.kill()
        process.wait(timeout=5)


@contextmanager
def _graceful_termination():
    # Make a main-thread SIGTERM run the owned-browser cleanup, like Ctrl-C.
    installed = threading.current_thread() is threading.main_thread()
    previous = signal.getsignal(signal.SIGTERM) if installed else None
    def interrupted(signum, frame):
        raise KeyboardInterrupt('Browser check terminated')
    if installed:
        signal.signal(signal.SIGTERM, interrupted)
    try:
        yield
    finally:
        if installed:
            signal.signal(signal.SIGTERM, previous)


def browser_check(target, output_dir, *, checks=None, browser=None, node='node',
                  viewport=(1320, 850), timeout=120., launch_timeout=15.,
                  fail_on_console_error=True, metadata=None):
    """Run browser checks in a fresh, owned Chrome/Chromium process.

    Args:
        target: Local HTML file/directory, file URL, or explicit HTTP(S) URL.
        output_dir: New directory for JSON, logs and screenshots. Never reused.
        checks: Optional consumer ``.mjs`` exporting ``default async (page)``.
            Omitting it checks document content and loaded image/font assets.
        browser: Chrome/Chromium executable; autodetected when omitted.
        node: Node.js 22+ executable. No npm dependency or browser download.
        viewport: Positive integer ``(width, height)`` viewport request in pixels.
        timeout: Positive finite deadline for the Node suite, in seconds.
        launch_timeout: Positive finite browser-readiness deadline, in seconds.
        fail_on_console_error: Fail for browser exceptions/error-level logs.
        metadata: Optional finite JSON object supplied by the plugin adapter.

    Returns:
        Report dict with status, named checks, provenance and artifact names.

    Raises:
        FileExistsError: Output directory exists; it remains untouched.
        ValueError: Invalid inputs before a browser is started.
        BrowserCheckFailed: Launch, test or timeout failure; diagnostics remain
            in ``error.output_dir``. Browser/profile cleanup still runs.

    The process uses an ephemeral profile and loopback-only DevTools connection;
    it never attaches to a user's running browser. No audio DSP, parameter
    mapping or screenshot-similarity threshold is inferred. Kill/crash cannot
    execute Python cleanup; ordinary failures, deadlines, Ctrl-C and main-thread
    SIGTERM do. See docs/api/browser.md for the JavaScript BrowserPage API.
    """
    if (not isinstance(viewport, (tuple, list)) or len(viewport) != 2
            or any(not isinstance(n, int) or isinstance(n, bool) or n < 1 for n in viewport)):
        raise ValueError('viewport must contain two positive integers')
    if any(not isinstance(n, (int, float)) or isinstance(n, bool) or not math.isfinite(n) or n <= 0 for n in (timeout, launch_timeout)):
        raise ValueError('Positive finite timeouts required')
    if metadata is not None and not isinstance(metadata, dict):
        raise ValueError('metadata must be a JSON object')
    json.dumps(metadata, allow_nan=False)
    url, source = _target_url(target)
    checks = Path(checks).resolve(strict=True) if checks else None
    if checks and (not checks.is_file() or checks.suffix != '.mjs'):
        raise ValueError('checks must be a .mjs file')
    output = Path(output_dir).resolve()
    output.mkdir(parents=True, exist_ok=False)
    runtime = Path(__file__).with_name('browser_runtime')
    report = {'status': 'running', 'target': url, 'dsp_lab': toolchain(),
              'viewport': list(viewport), 'metadata': metadata or {},
              'source_sha256': sha256(source) if source else None,
              'checks_sha256': sha256(checks) if checks else None,
              'runtime_sha256': {p.name: sha256(p) for p in runtime.glob('*.mjs')}}
    process = None
    started = time.monotonic()
    try:
        with _graceful_termination(), tempfile.TemporaryDirectory(prefix='browser-profile-', dir=output) as profile:
            executable = _browser_executable(browser)
            node_path = shutil.which(str(node))
            if not node_path:
                raise ValueError('Node.js 22+ not found; pass node= or --node')
            node_version = subprocess.check_output([node_path, '--version'], text=True, timeout=10).strip()
            if int(node_version.lstrip('v').split('.')[0]) < 22:
                raise ValueError('Node.js 22 or newer is required')
            report.update(browser=executable, browser_sha256=sha256(executable), node_version=node_version)
            command = [executable, '--headless', '--disable-gpu', '--no-first-run',
                       '--no-default-browser-check', '--disable-background-networking',
                       '--remote-debugging-address=127.0.0.1', '--remote-debugging-port=0',
                       '--user-data-dir=' + profile, '--window-size=%d,%d' % tuple(viewport), 'about:blank']
            with (output/'browser.log').open('w') as browser_log:
                process = subprocess.Popen(command, stdout=browser_log, stderr=browser_log,
                                           start_new_session=os.name != 'nt')
                try:
                    port_file = Path(profile)/'DevToolsActivePort'
                    deadline = time.monotonic()+launch_timeout
                    while True:
                        if process.poll() is not None:
                            raise ValueError('Browser exited before readiness; see browser.log')
                        if port_file.is_file():
                            lines = port_file.read_text().splitlines()
                            if lines and lines[0].isdigit():
                                break
                        if time.monotonic() >= deadline:
                            raise TimeoutError('Browser launch deadline exceeded')
                        time.sleep(.05)
                    config = {'endpoint': 'http://127.0.0.1:'+lines[0], 'target': url,
                              'output': str(output), 'checks': str(checks) if checks else None,
                              'viewport': list(viewport), 'fail_on_console_error': bool(fail_on_console_error)}
                    write_json(output/'config.json', config)
                    with (output/'driver.log').open('w') as driver_log:
                        completed = subprocess.run([node_path, str(runtime/'run.mjs'), str(output/'config.json')],
                                                   stdout=driver_log, stderr=driver_log, timeout=timeout)
                    result = json.loads((output/'checks.json').read_text())
                    report.update(result)
                    if completed.returncode or result.get('status') != 'passed':
                        raise ValueError(result.get('error', 'Browser checks failed'))
                finally:
                    _stop(process)
                    process = None
        report['elapsed_seconds'] = time.monotonic()-started
        write_json(output/'report.json', report)
        return report
    except (Exception, KeyboardInterrupt) as error:
        report.update(status='failed', error=str(error), elapsed_seconds=time.monotonic()-started)
        if (output/'checks.json').is_file():
            try:
                details = json.loads((output/'checks.json').read_text())
                report.update(checks=details.get('checks', []), browser_errors=details.get('browser_errors', []))
            except (ValueError, OSError):
                pass
        write_json(output/'report.json', report)
        if isinstance(error, KeyboardInterrupt):
            raise
        raise BrowserCheckFailed(str(error), output) from error
    finally:
        _stop(process)
