// SPDX-License-Identifier: MIT
/** Dependency-free Chrome DevTools browser-check client. Requires Node.js 22+. */
import fs from 'node:fs/promises';
import path from 'node:path';

/** Internal JSON-RPC transport; exported only for protocol regression tests. */
export class _Connection {
  constructor(socket, timeoutMs = 5000) {
    this.socket = socket;
    this.timeoutMs = timeoutMs;
    this.pending = new Map();
    this.sequence = 0;
    this.events = () => {};
    socket.addEventListener('message', event => {
      let message;
      try { message = JSON.parse(event.data); } catch { return; }
      if (message.id) {
        const request = this.pending.get(message.id);
        if (!request) return;
        this.pending.delete(message.id);
        clearTimeout(request.timer);
        if (message.error) request.reject(new Error(JSON.stringify(message.error)));
        else request.resolve(message.result);
      } else this.events(message);
    });
    socket.addEventListener('close', () => this.rejectAll(new Error('DevTools connection closed')));
    socket.addEventListener('error', () => this.rejectAll(new Error('DevTools connection failed')));
  }
  rejectAll(error) {
    for (const request of this.pending.values()) {
      clearTimeout(request.timer);
      request.reject(error);
    }
    this.pending.clear();
  }
  call(method, params = {}, timeoutMs = this.timeoutMs) {
    return new Promise((resolve, reject) => {
      const id = ++this.sequence;
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new Error(`DevTools timeout: ${method}`));
      }, timeoutMs);
      this.pending.set(id, { resolve, reject, timer });
      try { this.socket.send(JSON.stringify({ id, method, params })); }
      catch (error) { clearTimeout(timer); this.pending.delete(id); reject(error); }
    });
  }
  close() { this.socket.close(); }
}

/** A single controlled page in the fresh browser owned by browser_check(). */
export class BrowserPage {
  constructor(connection, outputDir) {
    this.connection = connection;
    this.outputDir = outputDir;
    this.checks = [];
    this.errors = [];
    this.loader = null;
    connection.events = message => {
      if (message.method === 'Page.frameNavigated' && !message.params.frame.parentId) {
        this.loader = message.params.frame.loaderId;
      } else if (message.method === 'Runtime.exceptionThrown') {
        this.errors.push({ kind: 'exception', details: message.params.exceptionDetails });
      } else if (message.method === 'Runtime.consoleAPICalled' && message.params.type === 'error') {
        this.errors.push({ kind: 'console', details: message.params.args.map(a => a.value ?? a.description) });
      } else if (message.method === 'Log.entryAdded' && message.params.entry.level === 'error') {
        this.errors.push({ kind: 'log', details: message.params.entry });
      }
    };
  }
  /** Open the only page in an isolated Chrome session at its loopback endpoint. */
  static async connect(endpoint, outputDir, { timeoutMs = 5000 } = {}) {
    const url = new URL(endpoint);
    if (!['127.0.0.1', 'localhost', '[::1]'].includes(url.hostname)) {
      throw new Error('DevTools endpoint must be loopback');
    }
    const response = await fetch(new URL('/json/list', url), { signal: AbortSignal.timeout(timeoutMs) });
    if (!response.ok) throw new Error(`DevTools discovery HTTP ${response.status}`);
    const target = (await response.json()).find(t => t.type === 'page');
    if (!target) throw new Error('No browser page available');
    const socket = new WebSocket(target.webSocketDebuggerUrl);
    await new Promise((resolve, reject) => {
      const timer = setTimeout(() => { socket.close(); reject(new Error('DevTools connection timeout')); }, timeoutMs);
      socket.addEventListener('open', () => { clearTimeout(timer); resolve(); }, { once: true });
      socket.addEventListener('error', () => { clearTimeout(timer); reject(new Error('DevTools connection failed')); }, { once: true });
    });
    const page = new BrowserPage(new _Connection(socket, timeoutMs), outputDir);
    await page.call('Runtime.enable');
    await page.call('Page.enable');
    await page.call('Log.enable');
    return page;
  }
  /** Send a raw CDP command when the common interaction helpers are insufficient. */
  call(method, params = {}, timeoutMs) { return this.connection.call(method, params, timeoutMs); }
  /** Navigate to an explicit file/HTTP(S) URL and wait for the load to complete. */
  async navigate(url) {
    const result = await this.call('Page.navigate', { url });
    if (result.errorText) throw new Error(`Navigation failed: ${result.errorText}`);
    if (result.loaderId) {
      const until = Date.now()+5000;
      while (this.loader !== result.loaderId) {
        if (Date.now() >= until) throw new Error('Navigation did not commit before timeout');
        await new Promise(resolve => setTimeout(resolve, 25));
      }
    }
    await this.waitFor('document.readyState === "complete"');
  }
  /** Evaluate trusted suite JavaScript; promises are awaited and values serialized. */
  async evaluate(expression) {
    const result = await this.call('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
    if (result.exceptionDetails) {
      throw new Error(result.exceptionDetails.exception?.description || result.exceptionDetails.text);
    }
    return result.result.value;
  }
  /** Fail a check if condition is falsy. */
  assert(condition, message = 'Assertion failed') { if (!condition) throw new Error(message); }
  /** Poll an expression until truthy, or throw after timeoutMs; never fit arbitrary delays silently. */
  async waitFor(expression, { timeoutMs = 5000, intervalMs = 50 } = {}) {
    if (!(timeoutMs > 0 && intervalMs > 0)) throw new Error('Positive wait timeouts required');
    const until = Date.now() + timeoutMs;
    do {
      const value = await this.evaluate(expression);
      if (value) return value;
      await new Promise(resolve => setTimeout(resolve, intervalMs));
    } while (Date.now() < until);
    throw new Error(`Timed out waiting for: ${expression}`);
  }
  /** Record one named, fail-fast check. A returned false or a thrown error fails it. */
  async check(name, callback) {
    if (this.checks.some(check => check.name === name)) throw new Error(`Duplicate check name: ${name}`);
    const started = Date.now();
    try {
      this.assert(await callback() !== false, name);
      this.checks.push({ name, status: 'passed', elapsed_ms: Date.now() - started });
    } catch (error) {
      this.checks.push({ name, status: 'failed', elapsed_ms: Date.now() - started, error: error.message });
      throw error;
    }
  }
  async _center(selector) {
    return this.evaluate(`(() => {
      const e = document.querySelector(${JSON.stringify(selector)});
      if (!e) throw new Error('Selector not found: ' + ${JSON.stringify(selector)});
      e.scrollIntoView({block:'center',inline:'center'});
      const r = e.getBoundingClientRect();
      if (!r.width || !r.height) throw new Error('Element has no visible bounds');
      return {x:r.x+r.width/2,y:r.y+r.height/2};
    })()`);
  }
  /** Click the visible centre of a selector through actual browser pointer events. */
  async click(selector) {
    const point = await this._center(selector);
    await this.call('Input.dispatchMouseEvent', { type: 'mouseMoved', ...point });
    await this.call('Input.dispatchMouseEvent', { type: 'mousePressed', ...point, button: 'left', clickCount: 1 });
    await this.call('Input.dispatchMouseEvent', { type: 'mouseReleased', ...point, button: 'left', clickCount: 1 });
  }
  /** Drag from a selector's centre by viewport pixels. Release is attempted even on failure. */
  async drag(selector, { dx = 0, dy = 0, steps = 8 } = {}) {
    if (!Number.isFinite(dx) || !Number.isFinite(dy) || !Number.isInteger(steps) || steps < 1) {
      throw new Error('Finite drag offsets and positive integer steps required');
    }
    const start = await this._center(selector);
    await this.call('Input.dispatchMouseEvent', { type: 'mousePressed', ...start, button: 'left', clickCount: 1 });
    try {
      for (let i = 1; i <= steps; ++i) {
        await this.call('Input.dispatchMouseEvent', { type: 'mouseMoved', x: start.x+dx*i/steps,
          y: start.y+dy*i/steps, button: 'left', buttons: 1 });
      }
    } finally {
      await this.call('Input.dispatchMouseEvent', { type: 'mouseReleased', x: start.x+dx,
        y: start.y+dy, button: 'left', clickCount: 1 });
    }
  }
  /** Set a native select element and dispatch its input/change events. */
  async select(selector, value) {
    await this.evaluate(`(() => {
      const e = document.querySelector(${JSON.stringify(selector)});
      if (!e || e.tagName !== 'SELECT') throw new Error('Expected a select element');
      e.value = ${JSON.stringify(String(value))};
      if (e.value !== ${JSON.stringify(String(value))}) throw new Error('Option not found');
      e.dispatchEvent(new Event('input',{bubbles:true}));e.dispatchEvent(new Event('change',{bubbles:true}));
    })()`);
  }
  /** Await document fonts and every img/CSS background image currently in the page. */
  async assertAssetsLoaded() {
    const failures = await this.evaluate(`(async () => {
      await document.fonts.ready;
      const urls = new Set();
      for (const e of document.querySelectorAll('*')) {
        if (e.tagName === 'IMG' && e.currentSrc) urls.add(e.currentSrc);
        for (const m of getComputedStyle(e).backgroundImage.matchAll(/url\\(["']?(.*?)["']?\\)/g)) urls.add(m[1]);
      }
      return (await Promise.all([...urls].map(url => new Promise(resolve => {
        const image = new Image();image.onload=()=>resolve(image.naturalWidth?null:url);
        image.onerror=()=>resolve(url);image.src=url;
      })))).filter(Boolean);
    })()`);
    this.assert(failures.length === 0, `Images failed to load: ${failures.join(', ')}`);
  }
  /** Fail for uncaught exceptions, console.error calls or browser error log entries. */
  assertNoErrors() { this.assert(this.errors.length === 0, `Browser reported ${this.errors.length} error(s)`); }
  /** Save a viewport PNG under the output directory; path traversal is rejected. */
  async screenshot(filename = 'screenshot.png') {
    if (!filename || path.basename(filename) !== filename || filename.includes('\\') || !filename.endsWith('.png')) {
      throw new Error('Screenshot must be a PNG basename inside the output directory');
    }
    const result = await this.call('Page.captureScreenshot', { format: 'png', captureBeyondViewport: false });
    const destination = path.join(this.outputDir, filename);
    await fs.writeFile(destination, Buffer.from(result.data, 'base64'));
    return destination;
  }
  /** Close only the DevTools socket. Python owns and cleans up the browser process. */
  close() { this.connection.close(); }
}
