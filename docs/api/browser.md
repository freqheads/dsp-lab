# Browser checking API

Public Python entry point: `dsp_lab.browser.browser_check`.
JavaScript suites receive a public `BrowserPage` instance. These APIs operate on
browser previews; plugin parameters, comparison objectives and selectors remain
the consuming repository's responsibility.

## Python

```python
from dsp_lab.browser import browser_check, BrowserCheckFailed

report = browser_check(
    'build/preview/index.html', 'measurements/ui-001',
    checks='comparison/check_preview.mjs',
    viewport=(1320, 850), timeout=120,
    metadata={'question': 'Do preset buttons update the displayed values?'},
)
assert report['status'] == 'passed'
```

### `browser_check(target, output_dir, *, checks=None, browser=None, node='node', viewport=(1320, 850), timeout=120., launch_timeout=15., fail_on_console_error=True, metadata=None)`

| Argument | Contract |
| --- | --- |
| `target` | Local HTML path, directory containing `index.html`, file URL, or explicit HTTP(S) URL. Local paths resolve strictly. No server/build is started. |
| `output_dir` | New directory. An existing directory raises `FileExistsError` without modifying it. |
| `checks` | Optional existing `.mjs` path exporting `default async function(page)`. `None` selects generic document/asset checks. |
| `browser` | Existing Chrome/Chromium executable. `None` searches PATH and normal macOS application locations. |
| `node` | Node.js 22+ executable name or path. No npm installation is required. |
| `viewport` | Two positive integer pixel dimensions, excluding booleans. The driver uses device scale factor 1. |
| `timeout` | Positive finite suite deadline, seconds. Individual DevTools commands also have a five-second deadline. |
| `launch_timeout` | Positive finite browser-readiness deadline, seconds. |
| `fail_on_console_error` | Default `True`: uncaught exceptions, error console calls and error browser logs fail the run. Set `False` only with an explicit consumer policy; errors remain in the report. |
| `metadata` | Optional finite JSON object recorded without interpretation. NaN/infinity are rejected. |

Returns a dictionary whose stable top-level fields include:

```json
{
  "status": "passed",
  "target": "file:///absolute/preview.html",
  "viewport": [1320, 850],
  "checks": [{"name": "Dial drag", "status": "passed", "elapsed_ms": 42}],
  "browser_errors": [],
  "dsp_lab": {"package": "freqheads-dsp-lab", "version": "1.1.0.dev0"},
  "source_sha256": "...",
  "checks_sha256": "...",
  "runtime_sha256": {"client.mjs": "...", "run.mjs": "..."},
  "node_version": "v22.x.x",
  "browser_version": "Chrome/...",
  "metadata": {},
  "elapsed_seconds": 1.2
}
```

Browser executable path/hash and diagnostics are also recorded. A plain local
path has an HTML source hash; URL targets can have `source_sha256: null`.
The report is finite JSON written atomically by Python. It does not hash every
asset in a preview automatically: supply plugin asset/build hashes as metadata
when needed. Historical evidence should retain its original hashes and pin.

### `BrowserCheckFailed`

A `ValueError` subclass for launch, protocol, suite and timeout failures.
`error.output_dir` is the resolved `Path` containing preserved diagnostics.
Validation errors before execution and `FileExistsError` are separate. Ctrl-C
and main-thread SIGTERM propagate `KeyboardInterrupt` after owned-process cleanup.

```python
try:
    browser_check('preview.html', 'measurements/ui-002')
except BrowserCheckFailed as error:
    print(error.output_dir / 'report.json')
```

The checker owns its browser process group and temporary profile. It does not
stop a user browser or reuse authentication state. The packaged runtime modules
are included in wheels and source distributions; their filesystem locations
are private implementation details.

## JavaScript suite API

Every method below is available on the `page` argument. Await asynchronous
methods. Suites execute trusted repository code, and fail fast on an assertion
or thrown error. Treat `page.checks` and `page.errors` as read-only evidence.

| Method | Result and behavior |
| --- | --- |
| `await page.check(name, asyncCallback)` | Run one uniquely named check. Records status and duration. A false return or exception fails it and propagates the error. A callback returning `undefined` passes unless it threw. |
| `page.assert(condition, message?)` | Throw when condition is falsy. |
| `await page.evaluate(expression)` | Evaluate trusted JavaScript, await its promise and return a JSON-serializable value. Browser exceptions propagate. Non-value/undefined results return `undefined`. |
| `await page.waitFor(expression, {timeoutMs=5000, intervalMs=50}={})` | Poll until a truthy value and return it; throw at the deadline. Use an expression safe while elements are still absent. |
| `await page.click(selector)` | Scroll a visible element into view and send actual centre-point mouse press/release events. Missing/zero-size elements fail. |
| `await page.drag(selector, {dx=0, dy=0, steps=8}={})` | Drag from its centre in viewport pixels. Offsets must be finite; steps a positive integer. Release is attempted even if movement fails. |
| `await page.select(selector, value)` | Set a native `SELECT`, validate the option exists, and dispatch bubbling input/change events. |
| `await page.assertAssetsLoaded()` | Await document fonts and load each current `IMG`/CSS background URL. Missing images throw; browser error logs catch font-loading errors under the default policy. Does not inspect off-screen selector states automatically. |
| `page.assertNoErrors()` | Throw for collected uncaught exceptions, `console.error`, or error-level browser logs. Called automatically after the suite by default. |
| `await page.screenshot(filename='screenshot.png')` | Write a viewport PNG under the output directory; returns its path. Absolute paths, traversal and non-PNG names are rejected. |
| `await page.navigate(url)` | Navigate to an explicit URL and wait for its document to commit/load. The initial target has already been navigated before the suite starts. |
| `await page.call(method, params={}, timeoutMs=5000)` | Raw Chrome DevTools command for advanced cases; returns the protocol result or throws. Keep raw plugin-specific usage local. |

`page.close()` closes the DevTools socket; normally leave it to the runner so
the final screenshot can be saved. `BrowserPage.connect()` is used internally
with the owned loopback endpoint; it rejects non-loopback endpoints. Consumer
suites should accept the supplied page instead of connecting to another browser.

### Testing boundaries

Protocol doubles exercise request IDs, disconnect rejection, deadlines and
pointer release. Process doubles exercise cleanup and failure reports. These
tests do not prove real UI behavior. Run the suite against the generated plugin
preview in an installed browser, and separately validate the plugin's native
bindings and target hardware when making runtime claims.
