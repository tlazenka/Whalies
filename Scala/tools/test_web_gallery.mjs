#!/usr/bin/env node
// The menu under a real pointer: letters, frames, the bubble of the extra bounce, previews and starting a level.
import assert from 'node:assert/strict';
import { openGame, refresh, readFrame, images, placeOf, close, press, moveTo, click, scene, captureFrames, oldProgressKey, storedGame } from './test_web.mjs';

const PICTURE = [71, 195]; // on the first of the six
const { browser, page, errors } = await openGame();
try {
  const picture = frame => images(frame, 'level1-568h.png');
  const letters = frame => images(frame, 'title_font.png');
  const swing = frame => images(frame, 'frame.png').map(frame => Math.round(placeOf(frame).rotation));
  await refresh(page, 15);
  assert.equal(await scene(page), 'gallery');
  let frame = await readFrame(page);
  assert.equal(images(frame, 'frame.png').length, 6);
  assert.deepEqual(frame.images.filter(image => /^level\d+\.png$/.test(image.asset)).map(image => image.asset), ['level1.png'], 'only the first level is open in a new game');
  assert.equal(letters(frame).length, 9, 'Gray Whale');
  assert.ok(letters(frame).every(letter => letter.alpha === 1), 'the title has faded in');
  const first = placeOf(images(frame, 'frame.png')[0]);
  close(first.width, 68.8, 'a frame is a fifth of its image');
  close(first.height, 102.8, 'a frame is a fifth of its image');
  assert.ok(Math.abs(first.x - 71.2) < 3 && Math.abs(first.y - 195.4) < 3, 'the first picture hangs on the left');
  const painting = placeOf(images(frame, 'level1.png')[0]);
  close(painting.width, 40, 'the painting fits its frame');
  close(painting.height, 60, 'the painting fits its frame');
  assert.ok(images(frame, 'level1.png')[0].order < images(frame, 'frame.png')[0].order, 'and is behind it');

  const [bubble, ...others] = images(frame, 'bubble01.png');
  assert.deepEqual(others, []);
  assert.equal(bubble.tint, '#d31895', 'the extra bounce is magenta');
  close(bubble.alpha, 150 / 255, 'and see-through');
  const before = swing(frame);
  await click(page, placeOf(bubble).x, placeOf(bubble).y);
  await refresh(page, 12);
  frame = await readFrame(page);
  assert.equal(images(frame, 'bubble01.png').length, 0, 'a touch takes the bubble away');
  assert.deepEqual(swing(frame), before, 'without a knock on the wall');
  assert.equal((await storedGame(page)).hasExtraBounce, false, 'and the game is saved');

  await click(page, 50, 90);
  await refresh(page, 3);
  frame = await readFrame(page);
  const dust = images(frame, 'dust.png');
  assert.ok(dust.length > 20 && dust.every(speck => speck.blend === 'lighter'), 'a letter turns to dust');
  await refresh(page, 20);
  frame = await readFrame(page);
  assert.equal(letters(frame).filter(letter => Math.round(letter.alpha * 255) === 100).length, 1, 'and stays as a trace of chalk');
  assert.notDeepEqual(swing(frame), before, 'the knock moved the pictures');

  await click(page, ...PICTURE);
  await refresh(page, 45);
  assert.equal(await scene(page), 'game', 'a tap on the picture starts its level');
  assert.equal(images(await readFrame(page), 'frame.png').length, 0, 'the menu has gone');
  await page.keyboard.press('m');
  await refresh(page, 60);
  assert.equal(await scene(page), 'gallery', 'M is QUIT');
  assert.equal(letters(await readFrame(page)).filter(letter => Math.round(letter.alpha * 255) === 100).length, 1, 'the letter is still dust');

  await press(page, ...PICTURE);
  await refresh(page, 55);
  assert.equal(picture(await readFrame(page)).length, 0, 'a picture opens after a second');
  await refresh(page, 15);
  assert.equal(picture(await readFrame(page)).length, 1);
  assert.deepEqual(placeOf(picture(await readFrame(page))[0]), { x: 160, y: 284, width: 320, height: 568, rotation: 0 });
  await page.mouse.up();
  await refresh(page, 10);
  assert.equal(picture(await readFrame(page)).length, 1, 'it stays when the finger lifts');
  await click(page, ...PICTURE);
  await refresh(page, 15);
  assert.equal(picture(await readFrame(page)).length, 0, 'the next tap closes it');
  assert.equal(await scene(page), 'gallery', 'and does nothing else');

  await press(page, ...PICTURE);
  await refresh(page, 40);
  await moveTo(page, 160, 420);
  await refresh(page, 40);
  assert.equal(picture(await readFrame(page)).length, 0, 'a finger that leaves the picture opens nothing');
  await moveTo(page, ...PICTURE);
  await refresh(page, 40);
  assert.equal(picture(await readFrame(page)).length, 0, 'coming back starts a new second');
  await refresh(page, 30);
  assert.equal(picture(await readFrame(page)).length, 1);
  await page.mouse.up();
  await click(page, ...PICTURE);
  await refresh(page, 15);

  await press(page, ...PICTURE);
  await refresh(page, 20);
  await page.evaluate(() => window.dispatchEvent(new Event('blur')));
  await refresh(page, 90);
  await page.evaluate(() => window.dispatchEvent(new Event('focus')));
  await page.mouse.up();
  await refresh(page, 5);
  assert.equal(await scene(page), 'gallery', 'a touch the system took away starts nothing');

  const frames = await captureFrames(page, () => page.keyboard.press('Enter'), 45);
  assert.equal(await scene(page), 'game', 'Enter opens the latest level');
  assert.ok(frames.some(frame => images(frame, 'frame.png').length === 6 && images(frame, 'level1-568h.png').length === 1), 'one scene falls away in tiles above the other');
  assert.deepEqual(errors, []);
} finally { await browser.close(); }

// The paintings of the other levels, in a game that has got that far. It was saved by this port before it had the
// original's saved game.
const advanced = await openGame({ stored: { [oldProgressKey]: 'whaley-progress|1\n6|false|false' } });
try {
  const { page } = advanced;
  await refresh(page, 15);
  for (const [number, x, y] of [[2, 160, 195], [3, 249, 195], [4, 71, 313], [5, 160, 313], [6, 249, 313]]) {
    const [card] = images(await readFrame(page), `level${number}.png`);
    assert.deepEqual(card.source, [0, 0, 320, 480]);
    close(placeOf(card).width, 40, 'a small painting');
    await press(page, x, y);
    await refresh(page, 70);
    const open = images(await readFrame(page), `level${number}-568h.png`);
    assert.equal(open.length, 1, `the painting of level ${number}`);
    assert.deepEqual(open[0].source, [0, 0, 320, 568]);
    await page.mouse.up();
    await click(page, x, y);
    await refresh(page, 15);
    assert.equal(await scene(page), 'gallery');
  }
  assert.deepEqual(advanced.errors, []);
} finally { await advanced.browser.close(); }
console.log('PASS: the menu: letters to dust, swinging pictures, the extra bounce, previews, leaving and cancelled touches, and starting a level.');
