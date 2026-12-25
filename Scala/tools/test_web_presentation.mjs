#!/usr/bin/env node
// What each level shows and in which order, in today's look and in the original's.
import assert from 'node:assert/strict';
import { openGame, refresh, readFrame, images, whales, placeOf, close, bitmapCharacters, drawnText, click, isPaused, scene } from './test_web.mjs';

const names = ['DRYDOCK AT LIVERPOOL', 'THE CREATION', 'IN THE OMNIBUS', 'LAS MENINAS', 'THE SCAPEGOAT', 'PEARL EARRING'];
const characters = await bitmapCharacters();

async function levels(look) {
  const today = look === 2026;
  const { browser, page, errors, resources } = await openGame({ query: today ? '' : '?look=2010' });
  try {
    for (let number = 1; number <= 6; number += 1) {
      await page.keyboard.press(String(number));
      await refresh(page, 1);
      const frame = await readFrame(page);
      assert.equal(await page.locator('#error').isHidden(), true);
      assert.equal(drawnText(frame, characters), names[number - 1].replaceAll(' ', ''), 'a level begins with its name');

      const paintings = images(frame, `level${number}-568h.png`);
      assert.equal(paintings.length, 1, 'one painting fills the screen');
      const [painting] = paintings;
      assert.deepEqual(painting.source, [0, 0, 320, 568]);
      assert.deepEqual(placeOf(painting), { x: 160, y: 284, width: 320, height: 568, rotation: 0 });
      close(painting.alpha, 190 / 255, 'the painting is dimmed as in the original');

      const [map] = frame.images.filter(image => image.map !== null);
      assert.match(map.asset, today ? /^whaleland-tileset\d?\.png$/ : /^tileset\d?\.png$/);
      assert.ok(map.order > painting.order, 'the tiles are over the painting');
      const whale = today ? whales(frame)[0] : images(frame, 'player.png').find(image => placeOf(image).width > 20);
      assert.ok(whale.order > map.order, 'the whale is over the tiles');
      const letters = images(frame, 'game_font.png');
      assert.ok(letters.every(letter => letter.alpha === 1 && letter.order > whale.order), 'the name is over the whale');

      const flames = images(frame, `${today ? 'whaleland-' : ''}flame0${number >= 4 ? 2 : 1}.png`);
      assert.ok(flames.every(flame => Math.abs(placeOf(flame).width - 24) < 1e-9 && [230, 100].includes(Math.round(flame.alpha * 255))), 'flames burn or smoulder');
      if (!today) assert.ok(flames.every(flame => placeOf(flame).rotation === 0), 'the original flames stand still');

      const scanlines = images(frame, 'scanlines-568h.png');
      assert.equal(scanlines.length, number <= 2 ? 1 : 0, 'scan lines are on the first two levels');
      if (number <= 2) {
        close(scanlines[0].alpha, today ? 128 / 255 : 1, 'and fainter today');
        assert.ok(scanlines[0].order > letters.at(-1).order);
      }
      const water = frame.fills.filter(fill => fill.color === '#6666ff');
      assert.equal(water.length, number >= 4 ? 1 : 0, 'the last three levels are under water');
      if (number >= 4) {
        close(water[0].alpha, (today ? 64 : 128) / 255, 'which is clearer today');
        assert.ok(water[0].order > letters.at(-1).order);
      }
      const strip = frame.fills.find(fill => fill.color === '#000000' && placeOf(fill).y === 556 && placeOf(fill).height === 24);
      assert.equal(strip !== undefined, number === 2 || number === 5, 'the sideways levels end above a black strip');
    }

    await page.keyboard.press('1');
    await refresh(page, 30);
    await click(page, 160, 16);
    await refresh(page, 20);
    const paused = await readFrame(page);
    assert.equal(await isPaused(page), true);
    assert.equal(drawnText(paused, characters), 'CONTINUEQUIT', 'the bar of a paused game');
    const icons = images(paused, 'player.png').filter(image => placeOf(image).width < 20)
      .sort((one, other) => placeOf(one).x - placeOf(other).x);
    assert.equal(icons.length, 2);
    assert.equal(icons[0].tint, '#ff0000', 'the whale beside QUIT is red');
    assert.ok(icons[0].matrix[3] < 0, 'and upside down');
    await click(page, 40, 16);
    await refresh(page, 60);
    assert.equal(await scene(page), 'gallery', 'QUIT leads to the menu');
    assert.equal(resources.has('whaley-expressions.png'), true);
    assert.deepEqual(errors, []);
  } finally { await browser.close(); }
}

await levels(2026);
await levels(2010);
console.log('PASS: names, paintings, maps, flames, scan lines, water and the bar of all six levels, in both looks.');
