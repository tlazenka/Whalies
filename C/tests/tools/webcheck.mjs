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
import { browse } from './browser.mjs';

const width = 400, height = 720;
const { tab, check, sleep, finish } = await browse('webcheck', process.argv[2] || 'build/gray-whale-c-pages', 'make gray-whale-c-pages', { width, height });
const { open, page, evaluate, waitFor, click, lit, bare } = await tab();

/* the word of web.js that the program is loaded and running, with nothing left to fetch */
const started = `document.readyState === 'complete' && Module.whaleyReady === true`;
const saved = `(() => { try { return window.localStorage.getItem('whaley.save'); } catch (e) { return null; } })()`;
const music = `JSON.stringify(Module.whaleyMusic && Module.whaleyMusic.state())`;

/* the game is 320 x 568 points, as large as fits and centred in the page */
async function tap(x, y) {
  const k = Math.min(width / 320, height / 568);
  await click((width - 320 * k) / 2 + x * k, (height - 568 * k) / 2 + y * k);
}

try {
  await open('index.html?fresh');
  if (await waitFor('the page finishes loading', started)) {
    check(true, 'the page loads and the program starts');
    check(await bare(), 'there is nothing on the page but the canvas');
    await sleep(1500);
    const lit0 = await lit();
    check(lit0 > 0.2, `the canvas shows a picture (${Math.round(lit0 * 100)}% of it is not black)`);
    const m0 = JSON.parse(await evaluate(music));
    check(!!m0 && /\/A\.mp3$/.test(m0.file) && m0.on && !m0.error, `the menu's music is asked for (${m0 ? m0.file.replace(/.*\//, '') : 'nothing'}${m0 && !m0.paused ? ', playing' : ''})`);
    check((await evaluate(saved)) === null, 'a fresh start has saved nothing yet');

    await tap(70, 195);                          /* the first level's picture */
    await sleep(2500);
    const save1 = await evaluate(saved);
    check(typeof save1 === 'string' && save1.startsWith('obj GameState'), `a click reaches the game, which saves (${save1 ? save1.length : 0} bytes)`);
    const m1 = JSON.parse(await evaluate(music));
    check(!!m1 && !m1.on, 'the click on the first picture starts the level (the music stops)');
    const lit1 = await lit();
    check(lit1 > 0.2, `the level is drawn (${Math.round(lit1 * 100)}% of the canvas is not black)`);

    await evaluate(`(() => { Object.defineProperty(document, 'hidden', { value: true, configurable: true }); document.dispatchEvent(new Event('visibilitychange')); })()`);
    await sleep(300);
    const save2 = await evaluate(saved);
    check(typeof save2 === 'string' && save2 !== save1, 'hiding the page saves the game in progress');

    await open('index.html');
    if (await waitFor('the page loads again', started)) {
      await sleep(1000);
      check((await evaluate(saved)) === save2, 'a reload finds the saved game and leaves it alone');
      check((await lit()) > 0.2, 'the menu is drawn again');
    }
  }
} catch (e) {
  check(false, `the check itself failed: ${e.message}`);
}
finish('the browser demo starts, draws, takes input, saves and loads');
