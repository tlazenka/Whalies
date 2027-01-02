/*
 * A page of the games in headless Chrome, for the programs that check one:
 * webcheck.mjs here, and Ada/tests/page.mjs for the desks.
 *
 * Needs Node 22 or later (for its WebSocket client) and Chrome or Chromium;
 * CHROME=/path/to/chrome names one that is not found by itself.  Nothing is
 * installed and nothing outside this machine is contacted.
 */
import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { existsSync, mkdtempSync, readFileSync, rmSync, statSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { extname, join, normalize, resolve } from 'node:path';

const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.mp3': 'audio/mpeg' };

function findChrome() {
  if (process.env.CHROME) return process.env.CHROME;
  const names = ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'chrome'];
  const dirs = (process.env.PATH || '').split(':');
  for (const name of names) for (const dir of dirs) if (dir && existsSync(join(dir, name))) return join(dir, name);
  const mac = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
  return existsSync(mac) ? mac : null;
}

/* how much of the canvas is not black, read in the frame it was drawn in: the most of ten, as a program may leave one out */
const litShare = `new Promise((done) => {
  const gl = document.getElementById('canvas'), c = document.createElement('canvas');
  let most = 0, left = 10;
  requestAnimationFrame(function look() {
    c.width = gl.width; c.height = gl.height;
    const g = c.getContext('2d');
    g.drawImage(gl, 0, 0);
    const p = g.getImageData(0, 0, c.width, c.height).data;
    let lit = 0;
    for (let i = 0; i < p.length; i += 4) if (p[i] > 24 || p[i + 1] > 24 || p[i + 2] > 24) lit++;
    most = Math.max(most, lit / (p.length / 4));
    if (--left) requestAnimationFrame(look); else done(most);
  });
})`;

/* the page is a canvas and nothing else: no text, no buttons */
const bare = `document.body.innerText.trim() === '' && [...document.body.children].every((e) => e.id === 'canvas' || e.tagName === 'SCRIPT')`;

/*
 * Serves a folder, which `make` command makes it, and opens a tab for its page.
 * `name` is the check's own, and `page` the size of the tab in points, with the
 * pixels in one of them.
 */
export async function browse(name, folder, command, { width, height, density = 1 }) {
  const root = resolve(folder);
  if (!existsSync(join(root, 'index.html'))) {
    console.error(`${name}: no index.html in ${root} (run "${command}" first)`);
    process.exit(2);
  }

  /* ---- a static file server ---- */

  const missing = [];
  const server = createServer((req, res) => {
    const path = normalize(decodeURIComponent(new URL(req.url, 'http://x').pathname)).replace(/^[/\\]+/, '');
    const file = join(root, path || 'index.html');
    if (!file.startsWith(root) || !existsSync(file) || !statSync(file).isFile()) {
      missing.push(req.url);
      res.writeHead(404).end();
      return;
    }
    const data = readFileSync(file);
    const range = /^bytes=(\d+)-(\d*)$/.exec(req.headers.range || '');
    const head = { 'Content-Type': types[extname(file)] || 'application/octet-stream', 'Accept-Ranges': 'bytes' };
    if (range) {                                 /* the audio element streams its file */
      const from = Number(range[1]), to = range[2] ? Number(range[2]) : data.length - 1;
      res.writeHead(206, { ...head, 'Content-Range': `bytes ${from}-${to}/${data.length}`, 'Content-Length': to - from + 1 });
      res.end(data.subarray(from, to + 1));
    } else {
      res.writeHead(200, { ...head, 'Content-Length': data.length });
      res.end(data);
    }
  });
  await new Promise((ok) => server.listen(0, '127.0.0.1', ok));

  /* ---- Chrome, driven through its DevTools protocol ---- */

  const chromePath = findChrome();
  if (!chromePath) {
    console.error(`${name}: no Chrome or Chromium found; set CHROME=/path/to/chrome`);
    process.exit(2);
  }
  const profile = mkdtempSync(join(tmpdir(), 'whaley-webcheck-'));
  const chrome = spawn(chromePath, [
    '--headless=new', '--remote-debugging-port=0', `--user-data-dir=${profile}`,
    '--no-sandbox', '--no-first-run', '--disable-background-networking', '--disable-sync', '--disable-component-update',
    '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist',   /* WebGL without a GPU */
    '--autoplay-policy=no-user-gesture-required', '--mute-audio', 'about:blank',
  ], { stdio: ['ignore', 'ignore', 'pipe'] });
  function leave(code) {
    try { chrome.kill(); } catch { /* gone already */ }
    server.close();
    setTimeout(() => {
      try { rmSync(profile, { recursive: true, force: true }); } catch { /* Chrome may still be letting go of it */ }
      process.exit(code);
    }, 300);
  }
  const watchdog = setTimeout(() => { console.error(`${name}: gave up after three minutes`); leave(1); }, 180000);

  const wsUrl = await new Promise((ok, no) => {
    let text = '';
    chrome.stderr.on('data', (chunk) => {
      text += chunk;
      const m = /DevTools listening on (ws:\/\/\S+)/.exec(text);
      if (m) ok(m[1]);
    });
    chrome.on('exit', (code) => no(new Error(`Chrome exited (${code}) before it could be talked to:\n${text}`)));
  }).catch((e) => { console.error(`${name}: ${e.message}`); leave(2); return new Promise(() => {}); });

  const ws = new WebSocket(wsUrl);
  await new Promise((ok, no) => { ws.onopen = ok; ws.onerror = () => no(new Error('cannot connect to Chrome')); });
  let nextId = 1, failed = false;
  const pending = new Map(), expects = new Set();
  const errors = [];
  ws.onmessage = (ev) => {
    const msg = JSON.parse(ev.data);
    if (msg.id && pending.has(msg.id)) {
      const { ok, no } = pending.get(msg.id);
      pending.delete(msg.id);
      if (msg.error) no(new Error(msg.error.message)); else ok(msg.result);
    } else if (msg.method === 'Runtime.exceptionThrown') {
      const d = msg.params.exceptionDetails;
      errors.push((d.exception && d.exception.description) || d.text);
    } else if (msg.method === 'Runtime.consoleAPICalled' && msg.params.type === 'error' && !expects.has(msg.sessionId)) {
      errors.push(msg.params.args.map((a) => a.value ?? a.description ?? '').join(' '));
    }
  };
  function send(method, params = {}, sessionId) {
    const id = nextId++;
    ws.send(JSON.stringify({ id, method, params, sessionId }));
    return new Promise((ok, no) => pending.set(id, { ok, no }));
  }

  /* ---- what a check has of it ---- */

  const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));
  function check(ok, what) {
    console.log(`${ok ? 'ok  ' : 'FAIL'}  ${what}`);
    if (!ok) failed = true;
  }

  /* A tab, or another one beside it. What a program says of a trouble that the check expects there is no error. */
  async function tab(trouble = false) {
    const { targetId } = await send('Target.createTarget', { url: 'about:blank' });
    const { sessionId } = await send('Target.attachToTarget', { targetId, flatten: true });
    if (trouble) expects.add(sessionId);
    const page = (method, params) => send(method, params, sessionId);
    await page('Runtime.enable');
    await page('Page.enable');
    await page('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: density, mobile: false });

    async function evaluate(expression) {
      const r = await page('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
      if (r.exceptionDetails) throw new Error(r.exceptionDetails.exception?.description || r.exceptionDetails.text);
      return r.result.value;
    }
    async function waitFor(what, expression, seconds = 60) {
      for (let t = 0; t < seconds * 10; t++) {
        if (await evaluate(expression).catch(() => false)) return true;
        await sleep(100);
      }
      check(false, `${what} (waited ${seconds} s)`);
      return false;
    }
    /* A program looks at the keys and at the pointer once per frame, and without a graphics card one can take a third of a second. */
    const frames = () => evaluate('new Promise((done) => requestAnimationFrame(() => requestAnimationFrame(() => requestAnimationFrame(done))))');
    async function click(x, y) {
      await page('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
      await page('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button: 'left', clickCount: 1 });
      await Promise.all([sleep(80), frames()]);
      await page('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button: 'left', clickCount: 1 });
    }
    return {
      page, evaluate, waitFor, click, frames,
      open: (address) => page('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/${address}` }),
      lit: () => evaluate(litShare),
      bare: () => evaluate(bare),
      close: () => send('Target.closeTarget', { targetId }),
    };
  }

  function finish(said) {
    check(errors.length === 0, errors.length ? `no errors on the page:\n      ${errors.join('\n      ')}` : 'no errors on the page');
    check(missing.length === 0, missing.length ? `nothing the page asked for was missing: ${missing.join(', ')}` : 'nothing the page asked for was missing');
    clearTimeout(watchdog);
    console.log(failed ? `${name}: FAILED` : `${name}: ${said}`);
    leave(failed ? 1 : 0);
  }
  return { tab, check, sleep, finish };
}
