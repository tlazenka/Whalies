#!/usr/bin/env node
// Games that were recorded from the original (Recordings/traces), played in the browser: the same touches at the same
// refreshes, through the real pointer and the page's animation frames. What the game saves has the time, the coins, the
// bubbles and the pictures' angles in it, to the last bit, and has to be what the original saved.
// Arguments: names of recordings that begin at the menu, instead of the usual ones.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { gunzipSync } from 'node:zlib';
import { openGame, portRoot, refresh, readSaves, saveKey } from './test_web.mjs';

const names = process.argv.length > 2 ? process.argv.slice(2) : ['first-game', 'menu-zoom', 'saved-game-menu', 'finishing-the-game'];
const mask = (1n << 64n) - 1n;
const digest = text => {
  let hash = 14695981039346656037n;
  for (let i = 0; i < text.length; i += 1) hash = ((hash ^ BigInt(text.charCodeAt(i))) * 1099511628211n) & mask;
  return `${text.length} ${hash.toString(16).padStart(16, '0')}`;
};
/** A save may be written more than once in a row; the page writes it once. */
const once = list => list.filter((item, index) => item !== list[index - 1]);

for (const name of names) {
  const file = path.join(portRoot, '../Recordings/traces', `${name}.trace.gz`);
  const lines = gunzipSync(await readFile(file)).toString('latin1').split('\n');
  assert.ok(lines.includes('M entry app') && lines.includes('M screen 320x568'), `${name} begins at the menu of the tall screen`);
  assert.ok(!lines.some(line => line.startsWith('A ')), `${name} has messages from iOS in it, which a browser does not send`);
  const saved = lines.filter(line => line.startsWith('D')).map(line => `${line.slice(2)}\n`).join('');
  // One point of the game is one pixel of the page, so that the pointer is where the finger was.
  const { browser, page, errors } = await openGame({ stored: saved ? { [saveKey]: saved } : {}, viewport: { width: 320, height: 568 }, deviceScaleFactor: 1 });
  try {
    let waiting = 0;
    let refreshes = 0;
    const catchUp = async () => { if (waiting) await refresh(page, waiting); refreshes += waiting; waiting = 0; };
    for (const line of lines) {
      const [kind, what, x, y] = line.split(' ');
      if (kind === 'V') waiting += 1;
      else if (kind === 'I') {
        await catchUp();
        if (what === 'b') { await page.mouse.move(Number(x), Number(y)); await page.mouse.down(); }
        else if (what === 'm') await page.mouse.move(Number(x), Number(y));
        else if (what === 'e') await page.mouse.up();
        else await page.evaluate(() => document.getElementById('game').dispatchEvent(new PointerEvent('pointercancel', { pointerId: 1 })));
      }
    }
    await catchUp();
    const recorded = once(lines.filter(line => line.startsWith('O save ')).map(line => line.slice(7)));
    assert.deepEqual(once((await readSaves(page)).map(digest)), recorded, `${name}: what the original saved`);
    assert.deepEqual(errors, []);
    console.log(`${name}: ${refreshes} refreshes, ${recorded.length} saved games, all as recorded`);
  } finally { await browser.close(); }
}
console.log('PASS: recorded games, played in the browser, save what the original saved.');
