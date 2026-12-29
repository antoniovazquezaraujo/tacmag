'use strict';

/*
 * Runtime coordinado TacMag.
 *
 * Imita en JavaScript la API que en el maestro real verá Lua como `tacmag`:
 * una sola aplicación global, estado en el coordinador, eventos táctiles
 * desde los píxeles y órdenes de luz/animación hacia ellos.
 */
(function (global) {
  function createCoordinator(options) {
    const opts = options || {};
    let pixels = (opts.pixels || []).map((pixel) => ({ ...pixel }));
    let nowMs = opts.nowMs || 0;
    const sendLight = opts.sendLight || (() => {});
    const log = opts.log || (() => {});
    const font = opts.font || {};
    const handlers = { touch: [], shape: [], neighbor: [] };
    const timers = [];
    let timerSeq = 0;

    function shape() {
      if (!pixels.length) {
        return { width: 0, height: 0, count: 0, is_rectangle: false };
      }
      const xs = pixels.map((p) => p.x);
      const ys = pixels.map((p) => p.y);
      const minX = Math.min(...xs);
      const maxX = Math.max(...xs);
      const minY = Math.min(...ys);
      const maxY = Math.max(...ys);
      const width = maxX - minX + 1;
      const height = maxY - minY + 1;
      return {
        width,
        height,
        count: pixels.length,
        min_x: minX,
        min_y: minY,
        is_rectangle: pixels.length === width * height
      };
    }

    function regionIndex(pixel, x, y, width, height) {
      const s = shape();
      if (!pixel || s.width < width || s.height < height) return null;
      const localX = pixel.x - s.min_x - x;
      const localY = pixel.y - s.min_y - y;
      if (localX < 0 || localX >= width || localY < 0 || localY >= height) return null;
      return localY * width + localX;
    }

    function command(pixel, order) {
      if (!pixel) return;
      sendLight(pixel.id, { pixel: { ...pixel }, ...order, at_ms: nowMs });
    }

    const tacmag = {
      on_touch(fn) { handlers.touch.push(fn); },
      on_shape(fn) { handlers.shape.push(fn); },
      on_neighbor(fn) { handlers.neighbor.push(fn); },
      every(ms, fn) {
        timers.push({ id: ++timerSeq, every: ms, next: nowMs + ms, fn });
      },
      after(ms, fn) {
        timers.push({ id: ++timerSeq, every: 0, next: nowMs + ms, fn });
      },
      shape,
      pixels() { return pixels.map((pixel) => ({ ...pixel })); },
      pixel_at(x, y) {
        const found = pixels.find((pixel) => pixel.x === x && pixel.y === y);
        return found ? { ...found } : null;
      },
      region_index: regionIndex,
      light(pixel, color, brightness) {
        command(pixel, { type: 'light', color, brightness: brightness == null ? 1 : brightness });
      },
      blink(pixel, color, periodMs, phaseMs) {
        command(pixel, { type: 'blink', color, period_ms: periodMs, phase_ms: phaseMs || 0 });
      },
      breathe(pixel, color, periodMs) {
        command(pixel, { type: 'breathe', color, period_ms: periodMs });
      },
      pattern(pixel, name) {
        command(pixel, { type: 'pattern', name });
      },
      off(pixel) {
        command(pixel, { type: 'off' });
      },
      all(color, brightness) {
        for (const pixel of pixels) tacmag.light(pixel, color, brightness);
      },
      clear() {
        for (const pixel of pixels) tacmag.off(pixel);
      },
      text(value, offset, color) {
        const s = shape();
        const raw = String(value || 'HOLA').toUpperCase()
          .normalize('NFD').replace(/[\u0300-\u036f]/g, '');
        const text = (raw || 'HOLA') + '   ';
        for (const pixel of pixels) {
          const localX = pixel.x - s.min_x;
          const localY = pixel.y - s.min_y;
          const row = localY - Math.floor((s.height - 5) / 2);
          let on = false;
          if (row >= 0 && row <= 4) {
            const column = localX + (offset || 0);
            const charIndex = Math.floor(column / 4) % text.length;
            const glyphColumn = column % 4;
            const glyph = font[text[charIndex]] || font['?'];
            on = glyphColumn !== 3 && glyph && glyph[row][glyphColumn] === '1';
          }
          if (on) tacmag.light(pixel, color || '#4ade80');
          else tacmag.off(pixel);
        }
      },
      now_ms() { return nowMs; },
      random(min, max) {
        return min + Math.floor(Math.random() * (max - min + 1));
      },
      log(message) { log(message); }
    };

    return {
      tacmag,
      setPixels(nextPixels) {
        pixels = (nextPixels || []).map((pixel) => ({ ...pixel }));
        const currentShape = shape();
        for (const fn of handlers.shape) fn(currentShape);
      },
      touch(pixelId) {
        const pixel = pixels.find((p) => p.id === pixelId);
        if (!pixel) return false;
        for (const fn of handlers.touch) fn({ ...pixel });
        return true;
      },
      neighbor(event) {
        for (const fn of handlers.neighbor) fn(event);
      },
      tick(nextNowMs) {
        nowMs = nextNowMs;
        const due = timers.filter((timer) => timer.next <= nowMs);
        for (const timer of due) {
          if (timer.every > 0) timer.next = nowMs + timer.every;
          else timers.splice(timers.indexOf(timer), 1);
          timer.fn();
        }
      }
    };
  }

  const api = { createCoordinator };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.TacMagCoordinator = api;
})(typeof window !== 'undefined' ? window : globalThis);
