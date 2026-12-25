#!/usr/bin/env node
// Saved games in the browser's local storage: one from before this port had the original's format, taking up a level
// at its last coin, the star, and what quitting and restarting forget. Where coins are comes from the TMX files.
import assert from 'node:assert/strict';
import { openGame, ready, refresh, readFrame, images, whales, placeOf, close, readLevel, bitmapCharacters, drawnText,
  click, scene, isPaused, storedGame, oldProgressKey, saveKey, FRAME } from './test_web.mjs';

const old = [
  'whaley-progress|1', '1|false|false',
  'whaley-checkpoint|1|1|ExtraBounce|28|480|9|0,1,28',
  'whaley-checkpoint|1|4|Normal|1|300|5|0,1'
].join('\n');
const characters = await bitmapCharacters();

/** The whale is at the coin, and the level's coins on screen are the ones that are left. */
function atCoin(frame, level, coin, taken) {
  const center = coin === null ? level.spawn : level.coins[coin];
  const left = Math.min(Math.max(center.x - 160, 0), level.width - 320);
  const bottom = Math.min(Math.max(center.y - 284, 0), level.height - 568);
  const [whale] = whales(frame);
  const at = placeOf(whale);
  close(at.x, center.x - left, 'the whale is where the coin was', 1);
  close(at.y, 568 - (center.y - bottom), 'the whale is where the coin was', 1);
  const key = (x, y) => `${Math.round(x)},${Math.round(y)}`;
  const expected = level.coins.filter((_, index) => !taken.includes(index))
    .map(point => ({ x: point.x - left, y: 568 - (point.y - bottom) }))
    .filter(point => point.x > -16 && point.x < 336 && point.y > -16 && point.y < 584).map(point => key(point.x, point.y)).sort();
  const shown = images(frame, 'coin.png').map(placeOf).filter(coin => coin.width > 20).map(coin => key(coin.x, coin.y)).sort();
  assert.deepEqual(shown, expected, 'the coins that are left');
}

const { browser, page, errors } = await openGame({ stored: { [oldProgressKey]: old } });
try {
  const [first, fourth] = [await readLevel(page, 1), await readLevel(page, 4)];
  const reload = async () => {
    await page.reload({ waitUntil: 'networkidle' });
    await ready(page);
    assert.equal(await scene(page), 'gallery');
  };
  const start = async number => {
    await page.keyboard.press(String(number));
    await page.clock.runFor(FRAME);
    return readFrame(page);
  };

  // The game is saved when the page goes, as the original's is when the app does.
  const leave = async () => {
    await page.evaluate(() => window.dispatchEvent(new PageTransitionEvent('pagehide', { persisted: true })));
    const game = await storedGame(page);
    await page.evaluate(() => window.dispatchEvent(new PageTransitionEvent('pageshow', { persisted: true })));
    return game;
  };

  assert.equal(await page.title(), 'Gray Whale');
  assert.equal(images(await readFrame(page), 'level4.png').length, 1, 'a level that was begun is open');
  assert.equal(images(await readFrame(page), 'level5.png').length, 0);

  const star = page.getByRole('switch', { name: 'Invincibility', exact: true });
  const checked = () => star.getAttribute('aria-checked');
  const toggled = async (action, expected, message) => { await action(); await page.clock.runFor(FRAME); assert.equal(await checked(), expected, message); };
  assert.equal(await checked(), 'false');
  await toggled(() => star.click(), 'true', 'a click on the star');
  assert.equal(await page.locator('#game').getAttribute('data-invincible'), 'true');
  assert.equal(await scene(page), 'gallery');
  await toggled(() => page.keyboard.press('Space'), 'false', 'Space on the star presses it once');
  await toggled(() => page.keyboard.press('Enter'), 'true', 'Enter on the star presses it once');
  assert.equal(await scene(page), 'gallery', 'and starts no level');
  await toggled(async () => { await page.keyboard.down('i'); await page.keyboard.down('i'); await page.keyboard.up('i'); }, 'false', 'I that is held down counts once');
  await toggled(() => page.keyboard.press('Control+i'), 'false', 'Control+I is the browser\'s');
  await toggled(() => page.keyboard.press('F1'), 'true', 'F1');
  await reload();
  assert.equal(await checked(), 'true', 'the star is remembered');

  let frame = await start(1);
  atCoin(frame, first, 28, [0, 1, 28]);
  assert.equal(drawnText(frame, characters), 'x0', 'the original\'s bar counts from where the level was taken up');
  await toggled(() => star.click(), 'false', 'the star works in a level');
  await toggled(() => page.keyboard.press('Space'), 'true', 'Space too, if the star has the focus');
  assert.equal(await isPaused(page), false, 'and does not pause');
  await refresh(page, 6);
  let game = await leave();
  const level = game.levels[0];
  assert.ok(level.collectiblesCaptured.length > 3, 'a coin beside the last one was taken');
  assert.deepEqual(level.collectiblesCaptured.slice(0, 3), [0, 1, 28]);
  assert.ok(level.totalTime > 8 && level.totalTime < 8.6, 'the clock goes on from the eight seconds of the old game');
  assert.equal(level.bubblesUsed, 9);
  assert.equal(level.gameMode, 1, 'with the extra bounce');
  assert.equal(game.levelsAchieved, 4);
  assert.equal(game.hasExtraBounce, false);
  assert.equal(drawnText(await readFrame(page), characters), `x${level.collectiblesCaptured.length - 3}`);
  const at = placeOf(whales(await readFrame(page))[0]);
  await click(page, at.x + 55, at.y + 55);
  await refresh(page, 2);
  game = await leave();
  assert.equal(game.levels[0].bubblesUsed, 10, 'a shot counts on');

  await reload();
  frame = await start(1);
  atCoin(frame, first, game.levels[0].checkpointIndex, game.levels[0].collectiblesCaptured);
  await page.keyboard.press('r');
  await page.clock.runFor(FRAME);
  frame = await readFrame(page);
  atCoin(frame, first, null, []);
  assert.equal(drawnText(frame, characters), 'DRYDOCKATLIVERPOOL', 'R starts the level anew');
  game = await storedGame(page);
  assert.deepEqual(game.levels[0].collectiblesCaptured, []);
  assert.equal(game.levels[0].checkpointIndex, -1);
  assert.deepEqual(game.levels[3].collectiblesCaptured, [0, 1], 'and leaves the others alone');

  await reload();
  atCoin(await start(4), fourth, 1, [0, 1]);
  await click(page, 160, 16);
  await refresh(page, 20);
  await click(page, 40, 16);
  await refresh(page, 60);
  assert.equal(await scene(page), 'gallery', 'QUIT');
  game = await storedGame(page);
  assert.deepEqual(game.levels[3].collectiblesCaptured, [], 'forgets the level\'s coins');
  assert.equal(game.levelsAchieved, 4, 'but not that it was reached');
  await reload();
  assert.equal(images(await readFrame(page), 'level4.png').length, 1);
  assert.deepEqual(errors, []);
} finally { await browser.close(); }

// Anything the game did not write counts as none, and does not stop it.
const cut = await openGame({ stored: { [saveKey]: 'obj GameState 5\nkey levelsAchieved\nint 7\n', [oldProgressKey]: 'whaley-progress|1\n9|x' } });
try {
  assert.equal(await cut.page.title(), 'Gray Whale');
  assert.equal(images(await readFrame(cut.page), 'level2.png').length, 0);
  assert.deepEqual(cut.errors, []);
} finally { await cut.browser.close(); }
console.log('PASS: an old saved game, levels taken up at their last coin, the star by mouse and keys, R, QUIT and a broken saved game.');
