#!/usr/bin/env node
/** The real linked Scala.js application, served by Play or from the Pages bundle; nothing of the game is replaced.
 * Run after starting Play/PostgreSQL: npm ci; npx playwright install chromium; npm test.
 * WHALEY_BROWSER_URL and WHALEY_BROWSER_EXECUTABLE are optional.
 * The exported helpers watch what is drawn and played, and the other tests use them. Importing this file does not run
 * its own test.
 */
import assert from 'node:assert/strict';
import { mkdir, readFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { chromium } from 'playwright';

export const portRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
export const saveKey = 'whaley.save';
export const oldProgressKey = 'whaley.progress.v1';
export const gameURL = process.env.WHALEY_BROWSER_URL ?? 'http://127.0.0.1:9000/';
/** What passes between two frames of the paused clock, which the game takes for one refresh of a 60 Hz display. */
export const FRAME = 16;

/** Opens the page, with its clock stopped at the first frame. `stored` is put in the local storage before that. */
export async function openGame({ stored = {}, hasTouch = false, query = '', viewport = { width: 1100, height: 900 }, deviceScaleFactor = 2 } = {}) {
  const browser = await chromium.launch({
    headless: true, executablePath: process.env.WHALEY_BROWSER_EXECUTABLE || undefined
  });
  try {
    const context = await browser.newContext({ viewport, deviceScaleFactor, hasTouch });
    const page = await context.newPage();
    const errors = [];
    const resources = new Set();
    page.on('pageerror', error => errors.push(error.message));
    page.on('console', message => {
      if (message.type() === 'error' || message.text().startsWith('Whaley')) errors.push(message.text());
    });
    page.on('requestfailed', request => {
      const failure = request.failure()?.errorText;
      // Navigation and pausing a streaming track may deliberately cancel it.
      if (failure !== 'net::ERR_ABORTED') errors.push(`${request.url()}: ${failure}`);
    });
    page.on('response', response => {
      if (response.status() >= 400) errors.push(`${response.status()} ${response.url()}`);
      else resources.add(new URL(response.url()).pathname.split('/').pop());
    });
    await page.addInitScript(observe);
    await page.addInitScript(({ stored, origin }) => {
      // Once: later loads of the page have what the application wrote.
      if (location.origin === origin && !sessionStorage.getItem('whaley.test.stored')) {
        for (const [key, value] of Object.entries(stored)) localStorage.setItem(key, value);
        sessionStorage.setItem('whaley.test.stored', 'true');
      }
    }, { stored, origin: new URL(gameURL).origin });
    await page.clock.install({ time: new Date('2026-01-01T00:00:00Z') });
    await page.clock.pauseAt(new Date('2026-01-01T00:01:00Z'));
    await page.goto(gameURL + query, { waitUntil: 'networkidle' });
    await ready(page);
    return { browser, context, page, errors, resources };
  } catch (error) {
    await browser.close();
    throw error;
  }
}

/** Runs in the page: keeps what is painted, saved and played. Every call still reaches the browser. */
function observe() {
  const observed = window.__whaleyObserved = {
    current: null, capture: false, frames: [], saves: [],
    audio: { starts: [], stops: [], plays: [], pauses: [], decoded: [], contexts: [], media: [] }
  };
  const assetName = value => { try { return new URL(value, location.href).pathname.split('/').pop(); } catch { return ''; } };
  const assetOf = image => image instanceof HTMLImageElement ? assetName(image.src) : image.getAttribute?.('data-whaley-asset') ?? null;
  // The game is painted on a canvas of its own size, which the visible one shows.
  const isPicture = canvas => canvas.width === 320 && canvas.height === 568 && canvas.id !== 'game' && !canvas.hasAttribute('data-whaley-asset');
  const proto = CanvasRenderingContext2D.prototype;
  const drawImage = proto.drawImage;
  const fillRect = proto.fillRect;
  const colors = new WeakMap();
  const matrix = context => { const m = context.getTransform(); return [m.a, m.b, m.c, m.d, m.e, m.f]; };
  proto.fillRect = function (x, y, width, height) {
    if (isPicture(this.canvas)) {
      if (x === 0 && y === 0 && width === 320 && height === 568 && this.getTransform().isIdentity && this.fillStyle === '#000000' && this.globalAlpha === 1) {
        // The black that every frame begins with.
        if (observed.current?.captured) observed.frames.push(observed.current);
        observed.frames = observed.frames.slice(-40);
        observed.current = { images: [], fills: [], sequence: 0, captured: observed.capture,
          scene: document.getElementById('game').getAttribute('data-scene') };
      } else observed.current.fills.push({ destination: [x, y, width, height], matrix: matrix(this),
        color: this.fillStyle, alpha: this.globalAlpha, order: observed.current.sequence++ });
    } else if (this.canvas.getAttribute('data-whaley-asset') && this.globalCompositeOperation === 'multiply') colors.set(this.canvas, this.fillStyle);
    return fillRect.call(this, x, y, width, height);
  };
  proto.drawImage = function (image, ...args) {
    if (isPicture(this.canvas)) {
      const size = args.length === 2 ? [image.width, image.height] : args.slice(-2);
      observed.current.images.push({ asset: assetOf(image), map: image.getAttribute?.('data-whaley-map') ?? null, tint: colors.get(image) ?? null,
        source: args.length === 8 ? args.slice(0, 4) : [0, 0, image.width, image.height], destination: [...args.slice(args.length === 8 ? 4 : 0, args.length === 8 ? 6 : 2), ...size],
        alpha: this.globalAlpha, blend: this.globalCompositeOperation, matrix: matrix(this), order: observed.current.sequence++ });
    }
    return drawImage.call(this, image, ...args);
  };
  const setItem = Storage.prototype.setItem;
  Storage.prototype.setItem = function (key, value) {
    if (this === window.localStorage && key === 'whaley.save') observed.saves.push(value);
    return setItem.call(this, key, value);
  };

  const bufferFiles = new WeakMap();
  const decodedFiles = new WeakMap();
  const arrayBuffer = Response.prototype.arrayBuffer;
  Response.prototype.arrayBuffer = function (...args) {
    const result = arrayBuffer.apply(this, args);
    result.then(buffer => bufferFiles.set(buffer, assetName(this.url))).catch(() => {});
    return result;
  };
  const decode = BaseAudioContext.prototype.decodeAudioData;
  BaseAudioContext.prototype.decodeAudioData = function (data, ...args) {
    if (!observed.audio.contexts.includes(this)) observed.audio.contexts.push(this);
    const result = decode.call(this, data, ...args);
    result?.then(buffer => {
      const asset = bufferFiles.get(data);
      decodedFiles.set(buffer, asset);
      observed.audio.decoded.push(asset);
    }).catch(() => {});
    return result;
  };
  const start = AudioBufferSourceNode.prototype.start;
  AudioBufferSourceNode.prototype.start = function (...args) {
    const result = start.apply(this, args);
    observed.audio.starts.push({ asset: decodedFiles.get(this.buffer), duration: this.buffer?.duration, state: this.context.state });
    return result;
  };
  const stop = AudioBufferSourceNode.prototype.stop;
  AudioBufferSourceNode.prototype.stop = function (...args) {
    const result = stop.apply(this, args);
    observed.audio.stops.push({ asset: decodedFiles.get(this.buffer) });
    return result;
  };
  const play = HTMLMediaElement.prototype.play;
  const pause = HTMLMediaElement.prototype.pause;
  HTMLMediaElement.prototype.play = function (...args) {
    if (!observed.audio.media.includes(this)) observed.audio.media.push(this);
    const asset = assetName(this.src);
    const result = play.apply(this, args);
    result?.then(() => observed.audio.plays.push({ asset, outcome: 'fulfilled' }),
      error => observed.audio.plays.push({ asset, outcome: 'rejected', error: error.name }));
    return result;
  };
  HTMLMediaElement.prototype.pause = function (...args) {
    if (!observed.audio.media.includes(this)) observed.audio.media.push(this);
    observed.audio.pauses.push({ asset: assetName(this.src) });
    return pause.apply(this, args);
  };
}

export async function ready(page) {
  await page.locator('#loading').waitFor({ state: 'hidden' });
  await page.bringToFront();
  assert.equal(await page.locator('#error').isHidden(), true, 'the application must load its real resources');
  // The first frame shows the scene the game starts with; no time has passed for the game.
  await page.clock.runFor(FRAME);
}
/** So many refreshes of the display. */
export const refresh = (page, frames) => page.clock.runFor(FRAME * frames);
export const readFrame = page => page.evaluate(() => window.__whaleyObserved.current);
export const readSaves = page => page.evaluate(() => window.__whaleyObserved.saves);
export const images = (frame, asset) => frame.images.filter(image => image.asset === asset);
export const scene = page => page.locator('#game').getAttribute('data-scene');
export const isPaused = async page => await page.locator('#game').getAttribute('data-paused') === 'true';
export const close = (actual, expected, message, tolerance = 1e-5) =>
  assert.ok(Math.abs(actual - expected) < tolerance, `${message}: ${actual} != ${expected}`);

/** The middle and the size of an image, in points of the game's screen from the top left. */
export function placeOf(image) {
  const [a, b, c, d, e, f] = image.matrix;
  const [x, y, width, height] = image.destination;
  return {
    x: a * (x + width / 2) + c * (y + height / 2) + e, y: b * (x + width / 2) + d * (y + height / 2) + f,
    width: Math.hypot(a, b) * width, height: Math.hypot(c, d) * height, rotation: Math.atan2(b, a) * 180 / Math.PI
  };
}
/** The whale of 2026 has a sheet of faces. */
export const whales = frame => images(frame, 'whaley-expressions.png');

export async function canvasPoint(page, x, y) {
  const bounds = await page.locator('#game').boundingBox();
  const scale = Math.min(bounds.width / 320, bounds.height / 568);
  return { x: bounds.x + (bounds.width - 320 * scale) / 2 + x * scale, y: bounds.y + (bounds.height - 568 * scale) / 2 + y * scale };
}
export async function press(page, x, y) {
  const p = await canvasPoint(page, x, y);
  await page.mouse.move(p.x, p.y);
  await page.mouse.down();
}
export async function moveTo(page, x, y) {
  const p = await canvasPoint(page, x, y);
  await page.mouse.move(p.x, p.y);
}
export async function click(page, x, y) {
  await press(page, x, y);
  await page.mouse.up();
}
export async function captureFrames(page, action, frames = 3) {
  await page.evaluate(() => {
    const output = window.__whaleyObserved;
    output.capture = true;
    output.frames = [];
    if (output.current) output.current.captured = false;
  });
  await action();
  await refresh(page, frames);
  return page.evaluate(() => {
    const output = window.__whaleyObserved;
    output.capture = false;
    return [...output.frames, ...(output.current?.captured ? [output.current] : [])];
  });
}
export async function waitForActual(check, message, timeout = 10000) {
  const deadline = Date.now() + timeout;
  while (Date.now() < deadline) {
    if (await check()) return;
    // Decoding and media go on while the page's clock stands: wait here, not in the page.
    await new Promise(resolve => setTimeout(resolve, 40));
  }
  assert.fail(message);
}

export const readAsset = name => readFile(path.join(portRoot, '../Assets', name), 'utf8');
/** The letters of the game's font by where they are on its image. */
export async function bitmapCharacters() {
  const text = await readAsset('game_font.fnt');
  return new Map(text.split(/\r?\n/).filter(line => line.startsWith('char ')).map(line => {
    const fields = Object.fromEntries([...line.matchAll(/(\w+)=(-?\d+)/g)].map(m => [m[1], Number(m[2])]));
    return [[fields.x, fields.y, fields.width, fields.height].join(','), String.fromCharCode(fields.id)];
  }));
}
export function drawnText(frame, characters) {
  return images(frame, 'game_font.png').map(image => {
    const value = characters.get(image.source.join(','));
    assert.ok(value, `a letter that is in the font: ${image.source}`);
    return value;
  }).join('');
}
/** A level's map as its TMX file has it, in points from the bottom left. */
export async function readLevel(page, number) {
  return page.evaluate(xml => {
    const map = new DOMParser().parseFromString(xml, 'application/xml').documentElement;
    const tile = Number(map.getAttribute('tilewidth'));
    const width = Number(map.getAttribute('width')) * tile;
    const height = Number(map.getAttribute('height')) * tile;
    const objects = [...map.querySelectorAll('objectgroup[name="Objects"] > object')];
    const property = (object, key) => object.querySelector(`properties > property[name="${key}"]`)?.getAttribute('value');
    const point = (object, half = 0) => ({
      x: Number(object.getAttribute('x')) + half,
      y: height - Number(object.getAttribute('y')) - Number(object.getAttribute('height') ?? 0) + half
    });
    return { width, height, spawn: point(objects.find(object => object.getAttribute('name') === 'PlayerOrigin'), 16),
      coins: objects.filter(object => property(object, 'IsCoin') === '1').map(object => point(object, 16)),
      bubbles: objects.filter(object => property(object, 'IsBubble') === '1').map(object => point(object, 22)) };
  }, await readAsset(`level${number}-568h.tmx`));
}

/** A saved game, as objects: the format is SavedGame.scala's. */
export function parseSave(text) {
  const lines = text.split('\n');
  let place = 0;
  const value = () => {
    const [kind, a, b] = lines[place++].split(' ');
    if (kind === 'null') return null;
    if (kind === 'int') return Number(a);
    if (kind === 'bool') return a === '1';
    if (kind === 'float') return new Float32Array(new Uint32Array([parseInt(a, 16)]).buffer)[0];
    if (kind === 'str') return lines[place++];
    assert.equal(kind, 'obj', `line ${place} of the saved game`);
    const fields = {};
    for (let i = 0; i < Number(b); i += 1) {
      const [word, name] = lines[place++].split(' ');
      assert.equal(word, 'key');
      fields[name] = value();
    }
    if (a === 'NSNumber') return fields.v;
    if (a === 'NSMutableArray') return Array.from({ length: fields['NS.count'] }, (_, i) => fields[`NS.object.${i}`]);
    if (a === 'NSMutableDictionary') return Object.fromEntries(Array.from({ length: fields['NS.count'] }, (_, i) => [fields[`NS.key.${i}`], fields[`NS.object.${i}`]]));
    return fields;
  };
  const game = value();
  assert.equal(lines.slice(place).join(''), '', 'nothing after the saved game');
  return game;
}
export const storedGame = async page => {
  const text = await page.evaluate(key => localStorage.getItem(key), saveKey);
  return text === null ? null : parseSave(text);
};

async function smoke() {
  const { browser, page, errors } = await openGame({ hasTouch: true });
  try {
    assert.equal(await scene(page), 'gallery');
    assert.equal(await page.title(), 'Gray Whale');
    const star = page.getByRole('switch', { name: 'Invincibility', exact: true });
    assert.equal(await page.locator('button:visible').count(), 1, 'the star is all there is beside the game');
    assert.equal(await page.locator('#states').count(), 0, 'and the state machines keep to themselves');
    assert.equal(await star.getAttribute('aria-checked'), 'false');
    const target = await star.boundingBox();
    assert.ok(target.width >= 44 && target.height >= 44, 'the star is easy to hit');
    assert.ok(await star.locator('polygon').getAttribute('points'), 'the star is drawn');

    await page.keyboard.press('1');
    await refresh(page, 40);
    assert.equal(await scene(page), 'game');
    const pixels = await page.locator('#game').evaluate(canvas => {
      const bounds = canvas.getBoundingClientRect();
      const data = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
      const colors = new Set();
      for (let i = 0; i < data.length; i += 16) colors.add(`${data[i]},${data[i + 1]},${data[i + 2]},${data[i + 3]}`);
      return { width: canvas.width, height: canvas.height, cssWidth: bounds.width, cssHeight: bounds.height, colors: colors.size };
    });
    assert.ok(Math.abs(pixels.width - pixels.cssWidth * 2) <= 1 && Math.abs(pixels.height - pixels.cssHeight * 2) <= 1, 'the canvas has the pixels of a dense display');
    close(pixels.cssWidth / pixels.cssHeight, 320 / 568, 'the shape of the phone', 0.01);
    assert.ok(pixels.colors > 30, 'the canvas shows the art');

    const bubbles = frame => images(frame, 'bubble01.png').length;
    const world = frame => frame.images.filter(image => image.asset !== 'game_font.png').map(image => [image.asset, image.source, image.matrix]);
    const shoot = async touch => {
      const before = await readFrame(page);
      assert.equal(whales(before).length, 1, 'the whale is on screen');
      const at = placeOf(whales(before)[0]);
      if (touch) {
        const point = await canvasPoint(page, at.x + 60, at.y + 55);
        await page.touchscreen.tap(point.x, point.y);
      } else await click(page, at.x + 60, at.y + 55);
      await refresh(page, 2);
      assert.equal(bubbles(await readFrame(page)), bubbles(before) + 1, 'one press makes one bubble');
    };
    await shoot(false);
    await shoot(true);

    await click(page, 160, 16);
    await refresh(page, 20);
    assert.equal(await isPaused(page), true, 'a press on the bar pauses');
    const still = world(await readFrame(page));
    await refresh(page, 60);
    assert.deepEqual(world(await readFrame(page)), still, 'nothing moves in a paused game');
    await click(page, 260, 16);
    await refresh(page, 20);
    assert.equal(await isPaused(page), false, 'CONTINUE goes on');
    assert.notDeepEqual(world(await readFrame(page)), still);

    await page.keyboard.press('2');
    await refresh(page, 40);
    close(placeOf(whales(await readFrame(page))[0]).width, 32, 'a sideways level is as large as the others');
    await shoot(true);
    await page.evaluate(() => window.dispatchEvent(new Event('blur')));
    await refresh(page, 20);
    const away = await readFrame(page);
    await refresh(page, 120);
    assert.deepEqual(world(await readFrame(page)), world(away), 'the game stands still while the window is not the active one');
    await page.evaluate(() => window.dispatchEvent(new Event('focus')));
    await refresh(page, 3);
    const back = await readFrame(page);
    assert.notDeepEqual(world(back), world(away), 'and goes on by itself');
    assert.ok(Math.abs(placeOf(whales(back)[0]).y - placeOf(whales(away)[0]).y) < 20, 'without making up for the time away');

    assert.deepEqual(errors, [], 'no errors of the application, its resources or its sound');
    await mkdir(path.join(portRoot, 'target'), { recursive: true });
    await page.screenshot({ path: path.join(portRoot, 'target', 'web-smoke.png') });
    console.log('PASS: the page, its canvas on a dense display, mouse and touch, pause and continue, and a window that is not active.');
  } finally { await browser.close(); }
}

/** With ?states, the page shows what the game's state machines do. */
async function states() {
  const { browser, page, errors } = await openGame({ query: '?states' });
  try {
    const panel = page.locator('#states');
    assert.match(await panel.textContent(), /^Menu: Idle/);
    await page.keyboard.press('Enter');
    await refresh(page, 45);
    assert.match(await panel.textContent(), /^Level 1: Playing\nFinger: Up\nWhale: .*\nBubbles: \d+ \w+.*\nFlames: \d+ Burning, /);
    await press(page, 160, 16);
    await refresh(page, 1);
    assert.match(await panel.textContent(), /^Level 1: Paused\n[^]*Stage: Playing --BarTouched--> Paused$/, 'the last step is at the end');
    assert.equal(await panel.evaluate(element => getComputedStyle(element).pointerEvents), 'none', 'the game can be touched through it');
    assert.deepEqual(errors, []);
    console.log('PASS: the state machines on view.');
  } finally { await browser.close(); }
}

if (process.argv[1] && import.meta.url === pathToFileURL(path.resolve(process.argv[1])).href) {
  await smoke();
  await states();
}
