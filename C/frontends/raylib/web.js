/*
 * What the browser does for the raylib front end.  Emscripten puts this at the
 * beginning of gray-whale-c-raylib.js (--pre-js), so that the page around the
 * game (shell.html) is a canvas and nothing else.  music.js is there as well.
 * Module is Emscripten's.
 */

/* ?level=3&mode=1 in the address starts in that level instead of at the menu;
 * ?fresh starts as a fresh install, whatever was saved; ?small is the 3.5-inch
 * screen; ?look=2010 is what the original drew. */
Module['arguments'] = (function () {
  var asked = new URLSearchParams(location.search), options = [];
  ['level', 'mode', 'look', 'still'].forEach(function (name) {
    if (asked.get(name)) options.push('--' + name, asked.get(name));
  });
  ['fresh', 'mute', 'invincible'].forEach(function (name) {
    if (asked.has(name)) options.push('--' + name);
  });
  if (asked.has('small')) options.push('--small-screen');
  if (window.matchMedia && matchMedia('(prefers-reduced-motion: reduce)').matches) options.push('--reduced-motion');
  return options;
})();

/* A hidden tab is the app in the background: the game is saved and stands
 * still.  (A tab that is closed is hidden first; pagehide is for the browsers
 * that do not say so.)  Calling into the program before it is loaded would
 * break the call for good. */
Module['whaleyReady'] = false;
Module['onRuntimeInitialized'] = function () { Module['whaleyReady'] = true; };
(function () {
  function hidden(is) {
    if (Module['whaleyReady'] && Module['_whaley_page_hidden']) Module['_whaley_page_hidden'](is ? 1 : 0);
  }
  document.addEventListener('visibilitychange', function () { hidden(document.hidden); });
  window.addEventListener('pagehide', function () { hidden(true); });
  window.addEventListener('pageshow', function () { hidden(document.hidden); });
})();
