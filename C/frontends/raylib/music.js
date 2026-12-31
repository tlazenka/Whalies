/*
 * The music of Gray Whale in a browser, for sounds.c. Emscripten puts this at
 * the beginning of the program (--pre-js): that of the game itself, and that of
 * the desks, where it is in a window.
 */

/* The two long music tracks are not packed into the game's data: the browser
 * streams them from beside the page.  It only lets a page make sound after the
 * first touch or key, so what could not be started is started then. */
Module['whaleyMusic'] = (function () {
  var audio = null, on = false;
  function apply() {
    if (!audio) return;
    if (on) {
      var started = audio.play();
      if (started && started.catch) started.catch(function () { /* not allowed yet */ });
    } else {
      audio.pause();
    }
  }
  ['pointerdown', 'touchend', 'keydown'].forEach(function (type) {
    window.addEventListener(type, function () { if (on && audio && audio.paused) apply(); }, true);
  });
  return {
    play: function (file, loop) {          /* a track from its beginning */
      if (audio) audio.pause();
      audio = new Audio(file);
      audio.loop = !!loop;
    },
    set: function (playing) { on = !!playing; apply(); },   /* a track that has run out starts over */
    state: function () {
      return audio ? { file: audio.src, on: on, paused: audio.paused, time: audio.currentTime, error: audio.error ? audio.error.code : 0 } : null;
    }
  };
})();
