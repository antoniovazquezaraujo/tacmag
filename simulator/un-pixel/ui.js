(function () {
  'use strict';
  const button = document.getElementById('pixel');
  const debug = document.getElementById('debug');
  const state = document.getElementById('state');
  const KEY = 'tacmag.un-pixel.last-app';
  let lastApp;
  try { lastApp = localStorage.getItem(KEY); } catch { /* Modo archivo/privado. */ }
  const device = new TacMagSinglePixel.SinglePixel({
    lastApp,
    saveLast(id) {
      try { localStorage.setItem(KEY, id); } catch { /* No impedir ejecutar. */ }
    }
  });
  let activeInput = null;
  let previousColor;
  function press(id) {
    if (activeInput !== null) return;
    activeInput = id;
    button.classList.add('pressed');
    device.down(performance.now());
  }
  function release(id) {
    if (activeInput !== id) return;
    activeInput = null;
    button.classList.remove('pressed');
    device.up(performance.now());
  }
  function cancel() {
    activeInput = null;
    button.classList.remove('pressed');
    device.cancel();
  }

  button.addEventListener('pointerdown', event => {
    if (event.button !== 0 || !event.isPrimary) return;
    event.preventDefault();
    button.focus({ preventScroll: true });
    button.setPointerCapture(event.pointerId);
    press(event.pointerId);
  });
  button.addEventListener('pointerup', event => release(event.pointerId));
  button.addEventListener('pointercancel', event => {
    if (activeInput === event.pointerId) cancel();
  });
  button.addEventListener('lostpointercapture', event => {
    if (activeInput === event.pointerId) cancel();
  });
  button.addEventListener('keydown', event => {
    if (!['Enter', ' '].includes(event.key)) return;
    event.preventDefault();
    if (!event.repeat) press(event.key);
  });
  button.addEventListener('keyup', event => {
    if (!['Enter', ' '].includes(event.key)) return;
    event.preventDefault();
    release(event.key);
  });
  button.addEventListener('contextmenu', event => event.preventDefault());
  button.addEventListener('blur', cancel);
  window.addEventListener('blur', cancel);
  document.addEventListener('visibilitychange', () => { if (document.hidden) cancel(); });

  function frame() {
    device.tick(performance.now());
    const snapshot = device.snapshot();
    if (snapshot.color !== previousColor) {
      button.style.setProperty('--pixel-light', snapshot.color);
      previousColor = snapshot.color;
    }
    if (debug.open) state.textContent = JSON.stringify(snapshot, null, 2);
    requestAnimationFrame(frame);
  }
  frame();
})();
