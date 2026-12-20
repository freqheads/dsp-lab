# Browser checks for plugin previews

DSP Lab owns the reusable browser lifecycle, Chrome DevTools transport,
interaction helpers, screenshots, diagnostics and report provenance. Each plugin
owns its preview, selectors, expected values and acceptance assertions.

## Install and run

Install the plugin's pinned `requirements-dsp-lab.txt`. Browser checks need
Node.js **22 or newer** and an existing Chrome or Chromium installation; they do
not need the analysis/host Python extras, npm packages or browser downloads.

```sh
python -m dsp_lab browser-check /absolute/path/preview.html \
  --output measurements/ui-smoke-001
python -m dsp_lab browser-check http://127.0.0.1:3000 \
  --checks comparison/check_preview.mjs --output measurements/ui-controls-001
```

The default smoke suite checks that the document has content and its image/font
assets load. Uncaught exceptions, `console.error` and browser error logs fail the
run. For a hosted page, start its server using the plugin's normal command first.
The checker does not build previews or start application servers implicitly.

`--browser /path/to/Chrome` selects a browser explicitly. `--node /path/to/node`
selects Node. `--viewport 1320x850` sets a deterministic viewport with device pixel
ratio 1. `--timeout 120` bounds the suite; `--launch-timeout 15` bounds browser
readiness. Use `browser-check --help` for all arguments.

Every output directory must be new. A run owns a fresh browser process and an
ephemeral profile, connects to its loopback DevTools endpoint, and cleans them
up on success, ordinary errors, timeouts, Ctrl-C and main-thread SIGTERM. It never
attaches to your running browser. Browser sandbox protections remain enabled.
SIGKILL or a machine crash cannot execute cleanup.

## Write a plugin-owned suite

Create a JavaScript ES module (`.mjs`) in the plugin repository:

```javascript
export default async function checkPreview(page) {
  await page.check('Assets load', async () => page.assertAssetsLoaded());
  await page.check('Preset navigation', async () => {
    await page.click('[data-testid="next-preset"]');
    page.assert(await page.evaluate(
      'document.querySelector("[data-testid=preset-name]").textContent === "Bright"'
    ), 'Expected the Bright preset');
  });
  await page.check('Dial drag', async () => {
    await page.drag('[data-testid="drive"]', {dy: -45});
    page.assert(await page.evaluate('window.previewState.drive > 0'), 'Drive did not move');
  });
}
```

Those selectors and state names are illustrative: use the plugin's actual
contract. The module receives a connected, navigated `BrowserPage`; it does not
import a private runtime path or reimplement WebSockets. Checks fail fast while
preserving earlier named results. See the [API reference](api/browser.md).

## Results and interpretation

- `report.json`: final status, named checks, durations, target/suite/runtime
  hashes, DSP Lab identity, Node/browser versions and optional adapter metadata.
- `checks.json`: JavaScript driver result and collected browser errors.
- `screenshot.png`: successful final viewport; `failure.png` is attempted on
  an assertion or runtime failure after a page connected.
- `browser.log`, `driver.log`, `config.json`: launch/protocol diagnostics.

The profile is removed; screenshots and diagnostics remain. A nonzero CLI exit
means setup or checks failed. Python callers receive `BrowserCheckFailed` with
the output directory. Existing output directories are never changed.

The checker validates a **browser-rendered preview**. A matching screenshot is
not proof of MPC/DAW runtime behavior, audio equivalence, touch-device behavior,
or complete visual identity. Test real plugin parameter bindings, meters,
save/reload and hardware behavior separately. Keep screenshot thresholds and
interpretation in the plugin suite; do not invent a universal pixel-error gate.

## Apply the same infrastructure across plugins

| Consumer | Keep in its repository |
| --- | --- |
| VoxShift | Concept control geometry, pitch/formant labels, preset navigation and meter assertions |
| FATSTACK | Drive/Output/oversampling expectations and its preview selectors |
| Focus DX | Priority/frequency/dynamics display expectations and UI selectors |
| Virion | Page/preset/oscillator selection expectations and instrument-specific state |

VoxShift's `comparison/check_skin_preview.mjs` is the first actual integration.
The others can run the same generic smoke command on their preview pages, then
add local suites without copying browser transport code. This change does not
silently edit their repositories or upgrade their existing dependency pins.

Local verification covered a plugin-independent HTML fixture and VoxShift's real
generated preview in installed Chrome. Unit tests use protocol/process doubles
for timeouts, disconnects, assertions and cleanup; they do not require Chrome.
