#!/usr/bin/env node
/*
 * Start the browser demo in headless Chrome and see that it is alive.
 *
 *     make gray-whale-c-pages
 *     node C/tests/tools/webcheck.mjs [build/gray-whale-c-pages]
 *
 * Serves the directory, opens index.html?fresh and checks that
 *   - the page loads and the program starts without an error,
 *   - there is nothing on the page but the canvas,
 *   - the canvas shows a picture (the menu), not blackness,
 *   - the music is asked for,
 *   - a click on the first level's picture reaches the game: it saves (into
 *     the page's local storage) and enters the level (the music stops),
 *   - hiding the page saves the game in progress, and a reload finds it.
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

const root = resolve(process.argv[2] || 'build/gray-whale-c-pages');
if (!existsSync(join(root, 'index.html'))) {
  console.error(`webcheck: no index.html in ${root} (run "make gray-whale-c-pages" first)`);
  process.exit(2);
}

/* ---- a static file server ------------------------------------------------ */

const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.mp3': 'audio/mpeg' };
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
  if (range) {                                   /* the audio element streams its file */
    const from = Number(range[1]), to = range[2] ? Number(range[2]) : data.length - 1;
    res.writeHead(206, { ...head, 'Content-Range': `bytes ${from}-${to}/${data.length}`, 'Content-Length': to - from + 1 });
    res.end(data.subarray(from, to + 1));
  } else {
    res.writeHead(200, { ...head, 'Content-Length': data.length });
    res.end(data);
  }
});
await new Promise((ok) => server.listen(0, '127.0.0.1', ok));
const origin = `http://127.0.0.1:${server.address().port}`;

/* ---- Chrome, driven through its DevTools protocol -------------------------- */

function findChrome() {
  if (process.env.CHROME) return process.env.CHROME;
  const names = ['google-chrome', 'google-chrome-stable', 'chromium', 'chromium-browser', 'chrome'];
  const dirs = (process.env.PATH || '').split(':');
  for (const name of names) for (const dir of dirs) if (dir && existsSync(join(dir, name))) return join(dir, name);
  const mac = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome';
  return existsSync(mac) ? mac : null;
}

const chromePath = findChrome();
if (!chromePath) {
  console.error('webcheck: no Chrome or Chromium found; set CHROME=/path/to/chrome');
  process.exit(2);
}
const profile = mkdtempSync(join(tmpdir(), 'whaley-webcheck-'));
const chrome = spawn(chromePath, [
  '--headless=new', '--remote-debugging-port=0', `--user-data-dir=${profile}`,
  '--no-sandbox', '--no-first-run', '--disable-background-networking', '--disable-sync', '--disable-component-update',
  '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist',   /* WebGL without a GPU */
  '--autoplay-policy=no-user-gesture-required', '--mute-audio', 'about:blank',
], { stdio: ['ignore', 'ignore', 'pipe'] });

let failed = false;
function finish(code) {
  try { chrome.kill(); } catch { /* gone already */ }
  server.close();
  setTimeout(() => {
    try { rmSync(profile, { recursive: true, force: true }); } catch { /* Chrome may still be letting go of it */ }
    process.exit(code);
  }, 300);
}
const watchdog = setTimeout(() => { console.error('webcheck: gave up after three minutes'); finish(1); }, 180000);

const wsUrl = await new Promise((ok, no) => {
  let text = '';
  chrome.stderr.on('data', (chunk) => {
    text += chunk;
    const m = /DevTools listening on (ws:\/\/\S+)/.exec(text);
    if (m) ok(m[1]);
  });
  chrome.on('exit', (code) => no(new Error(`Chrome exited (${code}) before it could be talked to:\n${text}`)));
}).catch((e) => { console.error(`webcheck: ${e.message}`); finish(2); });

const ws = new WebSocket(wsUrl);
await new Promise((ok, no) => { ws.onopen = ok; ws.onerror = () => no(new Error('cannot connect to Chrome')); });
let nextId = 1;
const pending = new Map();
const pageErrors = [];
ws.onmessage = (ev) => {
  const msg = JSON.parse(ev.data);
  if (msg.id && pending.has(msg.id)) {
    const { ok, no } = pending.get(msg.id);
    pending.delete(msg.id);
    if (msg.error) no(new Error(msg.error.message)); else ok(msg.result);
  } else if (msg.method === 'Runtime.exceptionThrown') {
    const d = msg.params.exceptionDetails;
    pageErrors.push((d.exception && d.exception.description) || d.text);
  } else if (msg.method === 'Runtime.consoleAPICalled' && msg.params.type === 'error') {
    pageErrors.push(msg.params.args.map((a) => a.value ?? a.description ?? '').join(' '));
  }
};
function send(method, params = {}, sessionId) {
  const id = nextId++;
  ws.send(JSON.stringify({ id, method, params, sessionId }));
  return new Promise((ok, no) => pending.set(id, { ok, no }));
}
const sleep = (ms) => new Promise((ok) => setTimeout(ok, ms));

const { targetId } = await send('Target.createTarget', { url: 'about:blank' });
const { sessionId } = await send('Target.attachToTarget', { targetId, flatten: true });
const page = (method, params) => send(method, params, sessionId);
await page('Runtime.enable');
await page('Page.enable');
await page('Emulation.setDeviceMetricsOverride', { width: 400, height: 720, deviceScaleFactor: 1, mobile: false });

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
function check(ok, what) {
  console.log(`${ok ? 'ok  ' : 'FAIL'}  ${what}`);
  if (!ok) failed = true;
}

/* how much of the canvas is not black, read in the frame it was drawn in */
const litShare = `new Promise((done) => requestAnimationFrame(() => {
  const gl = document.getElementById('canvas'), c = document.createElement('canvas');
  c.width = gl.width; c.height = gl.height;
  const g = c.getContext('2d');
  g.drawImage(gl, 0, 0);
  const p = g.getImageData(0, 0, c.width, c.height).data;
  let lit = 0;
  for (let i = 0; i < p.length; i += 4) if (p[i] > 24 || p[i + 1] > 24 || p[i + 2] > 24) lit++;
  done(lit / (p.length / 4));
}))`;
/* the word of web.js that the program is loaded and running, with nothing left to fetch */
const started = `document.readyState === 'complete' && Module.whaleyReady === true`;
/* the page is a canvas and nothing else: no text, no buttons */
const bare = `document.body.innerText.trim() === '' && [...document.body.children].every((e) => e.id === 'canvas' || e.tagName === 'SCRIPT')`;
const saved = `(() => { try { return window.localStorage.getItem('whaley.save'); } catch (e) { return null; } })()`;
const music = `JSON.stringify(Module.whaleyMusic && Module.whaleyMusic.state())`;

/* the game is 320 x 568 points, as large as fits and centred in the page */
async function tap(x, y) {
  const k = Math.min(400 / 320, 720 / 568), px = (400 - 320 * k) / 2 + x * k, py = (720 - 568 * k) / 2 + y * k;
  await page('Input.dispatchMouseEvent', { type: 'mouseMoved', x: px, y: py });
  await page('Input.dispatchMouseEvent', { type: 'mousePressed', x: px, y: py, button: 'left', clickCount: 1 });
  await sleep(80);                               /* the game looks at the pointer once per frame */
  await page('Input.dispatchMouseEvent', { type: 'mouseReleased', x: px, y: py, button: 'left', clickCount: 1 });
}

try {
  await page('Page.navigate', { url: `${origin}/index.html?fresh` });
  if (await waitFor('the page finishes loading', started)) {
    check(true, 'the page loads and the program starts');
    check(await evaluate(bare), 'there is nothing on the page but the canvas');
    await sleep(1500);
    const lit = await evaluate(litShare);
    check(lit > 0.2, `the canvas shows a picture (${Math.round(lit * 100)}% of it is not black)`);
    const m0 = JSON.parse(await evaluate(music));
    check(!!m0 && /\/A\.mp3$/.test(m0.file) && m0.on && !m0.error, `the menu's music is asked for (${m0 ? m0.file.replace(/.*\//, '') : 'nothing'}${m0 && !m0.paused ? ', playing' : ''})`);
    check((await evaluate(saved)) === null, 'a fresh start has saved nothing yet');

    await tap(70, 195);                          /* the first level's picture */
    await sleep(2500);
    const save1 = await evaluate(saved);
    check(typeof save1 === 'string' && save1.startsWith('obj GameState'), `a click reaches the game, which saves (${save1 ? save1.length : 0} bytes)`);
    const m1 = JSON.parse(await evaluate(music));
    check(!!m1 && !m1.on, 'the click on the first picture starts the level (the music stops)');
    const lit1 = await evaluate(litShare);
    check(lit1 > 0.2, `the level is drawn (${Math.round(lit1 * 100)}% of the canvas is not black)`);

    await evaluate(`(() => { Object.defineProperty(document, 'hidden', { value: true, configurable: true }); document.dispatchEvent(new Event('visibilitychange')); })()`);
    await sleep(300);
    const save2 = await evaluate(saved);
    check(typeof save2 === 'string' && save2 !== save1, 'hiding the page saves the game in progress');

    await page('Page.navigate', { url: `${origin}/index.html` });
    if (await waitFor('the page loads again', started)) {
      await sleep(1000);
      check((await evaluate(saved)) === save2, 'a reload finds the saved game and leaves it alone');
      check((await evaluate(litShare)) > 0.2, 'the menu is drawn again');
    }
  }
  check(pageErrors.length === 0, pageErrors.length ? `no errors on the page:\n      ${pageErrors.join('\n      ')}` : 'no errors on the page');
  check(missing.length === 0, missing.length ? `nothing the page asked for was missing: ${missing.join(', ')}` : 'nothing the page asked for was missing');
} catch (e) {
  check(false, `the check itself failed: ${e.message}`);
}
clearTimeout(watchdog);
console.log(failed ? 'webcheck: FAILED' : 'webcheck: the browser demo starts, draws, takes input, saves and loads');
finish(failed ? 1 : 0);
