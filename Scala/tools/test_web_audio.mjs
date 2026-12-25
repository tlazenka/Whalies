#!/usr/bin/env node
// The browser's own decoder, audio context and media elements, watched and not replaced.
import assert from 'node:assert/strict';
import { openGame, refresh, click, scene, isPaused, waitForActual, oldProgressKey } from './test_web.mjs';

const effects = ['bg01.mp3', 'bounce01.wav', 'coin01.wav', 'flame01.wav', 'goal01.wav', 'jump01.wav', 'knock.mp3', 'pause01.wav'];
const delay = milliseconds => new Promise(resolve => setTimeout(resolve, milliseconds));
const audio = page => page.evaluate(() => {
  const observed = window.__whaleyObserved.audio;
  return {
    starts: observed.starts, stops: observed.stops, plays: observed.plays, decoded: observed.decoded,
    contexts: observed.contexts.map(context => context.state),
    music: observed.media.map(element => ({
      asset: new URL(element.src, location.href).pathname.split('/').pop(), loop: element.loop,
      paused: element.paused, time: element.currentTime, ended: element.ended, duration: element.duration
    }))
  };
});
const track = (state, name = 'A.mp3') => state.music.find(item => item.asset === name);
const starts = (state, name) => state.starts.filter(item => item.asset === name).length;
const send = (page, ...names) => page.evaluate(names => names.forEach(name => window.dispatchEvent(new Event(name))), names);

async function effectsAndMusic() {
  const { browser, page, errors } = await openGame();
  try {
    let state = await audio(page);
    assert.deepEqual([state.plays, state.starts, state.contexts], [[], [], []], 'a browser allows no sound before the first press');

    await click(page, 50, 90);
    await waitForActual(async () => {
      state = await audio(page);
      return state.contexts.length === 1 && state.contexts[0] === 'running' && starts(state, 'knock.mp3') === 1 && !track(state)?.paused && track(state)?.time > 0.04;
    }, 'the first press is heard, and the music begins');
    await waitForActual(async () => (await audio(page)).decoded.length === effects.length, 'every effect can be decoded');
    state = await audio(page);
    assert.deepEqual([...state.decoded].sort(), effects);
    assert.equal(state.music.length, 1);
    assert.equal(track(state).loop, false, 'the music plays once');
    assert.ok(state.starts.every(item => item.duration > 0 && item.state === 'running'));

    const played = track(state).time;
    await page.getByRole('switch', { name: 'Invincibility', exact: true }).click();
    await waitForActual(async () => track(await audio(page)).time > played + 0.04, 'the star does not touch the music');
    assert.equal((await audio(page)).stops.length, state.stops.length);

    const knocks = starts(await audio(page), 'knock.mp3');
    await click(page, 50, 90);
    assert.equal(starts(await audio(page), 'knock.mp3'), knocks + 1, 'a sound that is there plays at once');
    await click(page, 71, 195);
    await refresh(page, 45);
    assert.equal(await scene(page), 'game');
    state = await audio(page);
    const stopped = track(state).time;
    assert.ok(track(state).paused && stopped > 0, 'a level has no music');
    assert.ok(state.stops.some(item => item.asset === 'knock.mp3'), 'and nothing of the menu goes on sounding');
    await delay(150);
    assert.ok(Math.abs(track(await audio(page)).time - stopped) < 0.03, 'the music waits where it was');

    await page.keyboard.press('Space');
    await refresh(page, 20);
    assert.equal(await isPaused(page), true);
    assert.equal(starts(await audio(page), 'pause01.wav'), 1, 'the bar can be heard');
    await page.keyboard.press('m');
    await refresh(page, 60);
    assert.equal(await scene(page), 'gallery');
    await waitForActual(async () => { state = await audio(page); return !track(state).paused && track(state).time > stopped + 0.04; }, 'the menu goes on with the music');
    assert.equal(state.music.length, 1);

    await send(page, 'blur');
    await waitForActual(async () => { state = await audio(page); return state.contexts[0] === 'suspended' && track(state).paused; }, 'a window that is not active is silent');
    const away = track(state).time;
    await delay(150);
    assert.ok(Math.abs(track(await audio(page)).time - away) < 0.03);
    const isBack = async () => { state = await audio(page); return state.contexts.length === 1 && state.contexts[0] === 'running' && state.music.length === 1 && !track(state).paused; };
    await send(page, 'focus');
    await waitForActual(isBack, 'and goes on when it is active again');
    await send(page, 'blur', 'focus', 'blur', 'focus', 'blur', 'focus');
    await waitForActual(isBack, 'also after a quick change of windows');
    await page.evaluate(() => window.dispatchEvent(new PageTransitionEvent('pagehide', { persisted: true })));
    await waitForActual(async () => { state = await audio(page); return state.contexts[0] === 'suspended' && track(state).paused; }, 'a page that was left is silent');
    await page.evaluate(() => window.dispatchEvent(new PageTransitionEvent('pageshow', { persisted: true })));
    await waitForActual(isBack, 'and goes on when the browser brings it back');
    assert.deepEqual(errors, []);
  } finally { await browser.close(); }
}

/** A sound that arrives late plays only if what asked for it is still there. */
async function lateSound() {
  const { browser, page, errors } = await openGame();
  let release;
  const gate = new Promise(resolve => { release = resolve; });
  let requested = false;
  try {
    await page.route('**/knock.mp3', async route => {
      const response = await route.fetch();
      requested = true;
      await gate;
      await route.fulfill({ response });
    });
    await click(page, 50, 90);
    await waitForActual(async () => requested, 'the first press asks for the sounds');
    await click(page, 71, 195);
    await refresh(page, 45);
    assert.equal(await scene(page), 'game');
    release();
    await waitForActual(async () => (await audio(page)).decoded.includes('knock.mp3'), 'the sound arrives');
    await delay(150);
    assert.equal(starts(await audio(page), 'knock.mp3'), 0, 'but the menu has gone');
    await page.keyboard.press('m');
    await refresh(page, 60);
    await click(page, 50, 90);
    assert.equal(starts(await audio(page), 'knock.mp3'), 1, 'the next knock is heard');
    assert.deepEqual(errors, []);
  } finally {
    release();
    await browser.close();
  }
}

/** The music of a finished game. A track that has run out starts over when the menu comes back, as AVAudioPlayer's does. */
async function finishedMusic() {
  const { browser, page, errors } = await openGame({ stored: { [oldProgressKey]: 'whaley-progress|1\n7|false|false' } });
  try {
    assert.equal(await page.title(), 'Glad Whale');
    await click(page, 50, 90);
    await waitForActual(async () => { const music = track(await audio(page), 'B.mp3'); return music && !music.paused && music.time > 0.04 && Number.isFinite(music.duration); }, 'the other track');
    await page.evaluate(() => {
      const element = window.__whaleyObserved.audio.media.find(item => item.src.endsWith('/B.mp3'));
      element.currentTime = element.duration - 0.2;
    });
    await waitForActual(async () => track(await audio(page), 'B.mp3').ended, 'the track runs out');
    const { plays } = await audio(page);
    await click(page, 50, 90);
    await delay(100);
    assert.equal((await audio(page)).plays.length, plays.length, 'touches do not start it again');
    await page.keyboard.press('1');
    await refresh(page, 5);
    await page.keyboard.press('m');
    await refresh(page, 60);
    assert.equal(await scene(page), 'gallery');
    await waitForActual(async () => { const state = await audio(page); const music = state.music.at(-1); return music.asset === 'B.mp3' && !music.paused && music.time > 0.04 && music.time < 5; }, 'the menu starts it over');
    assert.deepEqual(errors, []);
  } finally { await browser.close(); }
}

await effectsAndMusic();
await lateSound();
await finishedMusic();
console.log('PASS: sound after the first press, all effects, both tracks, late sounds, windows and pages that come and go, and a track that runs out.');
