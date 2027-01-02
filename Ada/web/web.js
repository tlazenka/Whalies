/*
 * What the browser does for the desks. Emscripten puts this at the beginning of whaley-ada.js (--pre-js), so that the page around them (shell.html) is
 * a canvas and nothing else. Module, FS, IDBFS and ENV are Emscripten's. page.c calls keep(), and takes what is `pasted`.
 */

/* ?user=whaley&look=beos in the address is --user whaley --look beos in a terminal. ?log=none keeps nothing. */
Module['arguments'] = (function () {
  var asked = new URLSearchParams(location.search), options = [];
  ['log', 'user', 'look', 'language'].forEach(function (name) {
    if (asked.get(name)) options.push('--' + name, asked.get(name));
  });
  ['room', 'stream', 'music', 'script', 'mute'].forEach(function (name) {
    if (asked.has(name)) options.push('--' + name);
  });
  return options;
})();

/* The folder of the log, with all that is beside it. The browser keeps it for this site. Of two pages that are open at a time only the first one
 * has it, or each would write over what the other one has kept. Without it the desks say that the log can't be saved. */
Module['keep'] = function () { };
Module['preRun'] = [].concat(Module['preRun'] || [], function () {
  var folder = '/whaley-ada', busy = false, again = false;

  function keep() {
    if (busy) { again = true; return; }
    busy = true;
    again = false;
    FS.syncfs(false, function (error) {
      busy = false;
      if (error) console.error(error);
      else if (again) keep();
    });
  }

  function begin(kept) {
    ENV['WHALEY_LOG'] = (kept ? folder : '/nowhere') + '/events.sqlite';
    if (kept) Module['keep'] = keep;
    removeRunDependency(folder);
  }

  function bring() {
    FS.mkdir(folder);
    FS.mount(IDBFS, {}, folder);
    FS.syncfs(true, function (error) {
      if (error) console.error(error);
      begin(!error);
    });
  }

  addRunDependency(folder);
  if (!navigator.locks) return bring();
  var patience = new AbortController();          /* A page that is loaded again may have to wait a moment for itself. */
  setTimeout(function () { patience.abort(); }, 1000);
  navigator.locks.request(folder, { signal: patience.signal }, function () {
    bring();
    return new Promise(function () { });         /* The folder is this page's until it is closed. */
  }).catch(function () { begin(false); });
});

/* The keys that the desks have a use for don't do what else they do in a browser, such as F5 or Ctrl-L. Those that end in a letter still have
 * to become one, and Ctrl-V has to paste. */
window.addEventListener('keydown', function (event) {
  var word = event.ctrlKey || event.metaKey, key = event.key;
  if (/^F([1-9]|10)$/.test(key) || (word && /^[alnpsyz/]$/i.test(key)) || ((word || event.altKey) && /^(Arrow|Home$|End$)/.test(key))) event.preventDefault();
}, true);
window.addEventListener('keypress', function (event) { event.preventDefault(); });
window.addEventListener('paste', function (event) {
  Module['pasted'] = event.clipboardData.getData('text/plain');
  event.preventDefault();
});

/* A browser lets nothing be heard until somebody has done something. miniaudio, in raylib, waits for a finger or the mouse. A key is as good. */
window.addEventListener('keydown', function () {
  if (window.miniaudio) window.miniaudio.devices.forEach(function (device) {
    if (device && device.webaudio && device.webaudio.state === 'suspended') device.webaudio.resume();
  });
}, true);

/* Whoever touches the page is there, and Whaley's games go on. raylib knows it by the focus, and a finger alone doesn't bring that back to the
 * canvas: raylib keeps the browser from taking it for a mouse. */
window.addEventListener('pointerdown', function () {
  Module['canvas'].focus({ preventScroll: true });
  Module['canvas'].dispatchEvent(new FocusEvent('focus'));
}, true);

/* Two fingers would make the page larger in Safari, whatever the canvas says. */
document.addEventListener('gesturestart', function (event) { event.preventDefault(); });
