#!/usr/bin/env node
/*
 * Starts the page of the desks in headless Chrome, and sees whether it does what it should:
 *
 *     make whaley-ada-pages
 *     node Ada/tests/page.mjs [build/whaley-ada-pages]
 *
 *   - the program starts without an error, and there is nothing on the page but the canvas,
 *   - the canvas has as many pixels as the screen has there, and a picture in them,
 *   - what is typed gets into the query, which is run, and then the log has it,
 *   - the browser keeps the log, a second page that is open at the same time leaves it alone, and one that is loaded again goes on with it.
 *
 * C/tests/tools/browser.mjs says what it needs.
 */
import { browse } from '../../C/tests/tools/browser.mjs';

const { tab, check, sleep, finish } = await browse('page', process.argv[2] || 'build/whaley-ada-pages', 'make whaley-ada-pages', { width: 1080, height: 720, density: 2 });
const { open, page, evaluate, waitFor, frames, lit, bare } = await tab();

const typed = ' OR year = 1931';                 /* The first window has a query, and the caret is at its end. */
const started = 'canvas.width !== 300';          /* The program has given the canvas a size. Until then it has that of any canvas. */
/* FS is Emscripten's, and events.sqlite the log. SQLite has a text there as it is. */
const there = 'FS.analyzePath("/whaley-ada/events.sqlite").exists';
const logged = `${there} && new TextDecoder('latin1').decode(FS.readFile('/whaley-ada/events.sqlite')).includes('${typed}')`;
const kept = `new Promise((done) => {
  const asked = indexedDB.open('/whaley-ada');
  asked.onsuccess = () => {
    const file = asked.result.transaction('FILE_DATA').objectStore('FILE_DATA').get('/whaley-ada/events.sqlite');
    file.onsuccess = () => { asked.result.close(); done(!!file.result && new TextDecoder('latin1').decode(file.result.contents).includes('${typed}')); };
  };
})`;

async function key(name, text) {
  const what = { key: name, code: name, windowsVirtualKeyCode: name === 'Enter' ? 13 : text.toUpperCase().charCodeAt(0) };
  await page('Input.dispatchKeyEvent', { type: 'keyDown', text, ...what });
  await frames();                                /* A key that goes up before the desks look at it has not been there for them. */
  await page('Input.dispatchKeyEvent', { type: 'keyUp', ...what });
}

try {
  await open('index.html');
  if (await waitFor('the page is loaded', started)) {
    check(true, 'the program starts');
    check(await bare(), 'there is nothing on the page but the canvas');
    await sleep(1500);
    const size = await evaluate('[canvas.width, canvas.height].join(" x ")');
    check(size === '2160 x 1440', `the canvas has as many pixels as the screen (${size})`);
    const share = await lit();
    check(share > 0.3, `there is a picture on it (${Math.round(share * 100)}% of it is not black)`);

    for (const letter of typed) await key(letter, letter);
    await key('Enter', '\r');
    await waitFor('the query that was typed is run, and in the log', logged, 10) && check(true, 'the query that was typed is run, and in the log');
    await waitFor('the browser keeps the log', kept, 10) && check(true, 'the browser keeps the log');

    const second = await tab(true);              /* It says that it can't save a log. */
    await second.open('index.html');
    if (await second.waitFor('a second page is loaded', started)) check(!(await second.evaluate(there)), 'a second page leaves the log alone');
    await second.close();

    await open('index.html?again');
    if (await waitFor('the page is loaded again', started)) check(await evaluate(logged), 'a page that is loaded again goes on with the log');
  }
} catch (e) {
  check(false, `the check itself failed: ${e.message}`);
}
finish('the desks start, draw, take what is typed, and keep their log');
