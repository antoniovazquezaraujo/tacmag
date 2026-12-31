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
    // Módulos de capacidad (batería/sonido/radio): no ocupan celda
    // de pantalla; se anuncian aparte (docs/actual/modulos.md).
    let modules = (opts.modules || []).map((mod) => ({ ...mod }));
    let power = { level: null, charging: true, ...(opts.power || {}) };
    let presenceLevel = 0;
    const motionHandlers = [];
    const handlers = { touch: [], release: [], longTouch: [], shape: [], neighbor: [], capability: [] };
    const LONG_TOUCH_MS = 600; // mismo umbral que el binding C
    // Señal de vida del dedo, como en el maestro real: el esclavo
    // repite el pulsado cada 200 ms y el toque largo solo dispara
    // con un refresco fresco. Aquí repetir = llamar touch() otra
    // vez con el mismo id (la UI lo hace mientras el ratón sigue).
    const TOUCH_FRESH_MS = 350;
    const pressed = new Map(); // id -> {startMs, lastRefreshMs, confirmedHeldMs, longFired}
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
      on_release(fn) { handlers.release.push(fn); },
      on_long_touch(fn) { handlers.longTouch.push(fn); },
      on_shape(fn) { handlers.shape.push(fn); },
      on_neighbor(fn) { handlers.neighbor.push(fn); },
      on_capability(fn) { handlers.capability.push(fn); },
      power: {
        level() { return power.level; },
        charging() { return Boolean(power.charging); },
        sources() {
          const sources = modules
            .filter((mod) => mod.type === 'bateria')
            .map((mod) => ({ type: 'bateria', id: mod.id, level: mod.level ?? null }));
          if (power.charging) sources.unshift({ type: 'usb', level: null });
          return sources;
        }
      },
      sound: {
        available() { return modules.some((mod) => mod.type === 'sonido'); },
        note() { return false; },
        tone() { return false; },
        stop() { return false; }
      },
      radio: {
        available() { return modules.some((mod) => mod.type === 'radio'); },
        send() { return false; }
      },
      presence: {
        available() { return modules.some((mod) => mod.type === 'presencia'); },
        level() { return tacmag.presence.available() ? presenceLevel : 0; },
        on_motion(fn) { motionHandlers.push(fn); }
      },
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
      // Misma regla que el binding Lua (firmware/rp2354-master/
      // tacmag_lua.c, docs/historia/validacion-texto.md): el texto mide
      // len*4-1 columnas x 5 filas y se centra sobre la caja
      // envolvente de la forma. Vertical siempre:
      // origenY = floor((alto-5)/2). Horizontal si cabe
      // (len*4-1 <= ancho): origenX = floor((ancho-(len*4-1))/2)
      // y offset se ignora (sin scroll). Si no cabe, scroll con
      // ciclo (len+3)*4 columnas, centrado vertical igualmente.
      // En formas irregulares las celdas ausentes no reciben orden.
      text(value, offset, color) {
        const s = shape();
        const normalized = String(value || 'HOLA').toUpperCase()
          .normalize('NFD').replace(/[\u0300-\u036f]/g, '');
        const raw = normalized || 'HOLA';
        const textWidth = raw.length * 4 - 1;
        const fits = textWidth <= s.width;
        const originX = fits ? Math.floor((s.width - textWidth) / 2) : 0;
        const originY = Math.floor((s.height - 5) / 2);
        const cycle = (raw.length + 3) * 4;
        const scroll = Math.trunc(offset || 0);
        for (const pixel of pixels) {
          const localX = pixel.x - s.min_x;
          const localY = pixel.y - s.min_y;
          const row = localY - originY;
          let on = false;
          if (row >= 0 && row <= 4) {
            let column;
            if (fits) {
              column = localX - originX;
              if (column < 0 || column >= textWidth) column = -1;
            } else {
              column = (((localX + scroll) % cycle) + cycle) % cycle;
            }
            if (column >= 0) {
              const charIndex = Math.floor(column / 4);
              const glyphColumn = column % 4;
              const glyph = charIndex < raw.length
                ? (font[raw[charIndex]] || font['?'])
                : font[' '];
              on = glyphColumn !== 3 && glyph && glyph[row][glyphColumn] === '1';
            }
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
        const previous = new Map(pixels.map((pixel) => [pixel.id, pixel]));
        pixels = (nextPixels || []).map((pixel) => ({ ...pixel }));
        // Un píxel retirado con el dedo puesto nunca mandará su
        // soltar: sintetizarlo aquí o la app se queda con el dedo
        // (y p. ej. el pincel de dibujo) bloqueado para siempre.
        const present = new Set(pixels.map((pixel) => pixel.id));
        for (const [id, entry] of [...pressed]) {
          if (present.has(id)) continue;
          pressed.delete(id);
          const pixel = previous.get(id);
          if (pixel) {
            for (const fn of handlers.release) {
              fn({ ...pixel }, nowMs - entry.startMs);
            }
          }
        }
        const currentShape = shape();
        for (const fn of handlers.shape) fn(currentShape);
      },
      touch(pixelId) {
        const pixel = pixels.find((p) => p.id === pixelId);
        if (!pixel) return false;
        pressed.set(pixelId, { startMs: nowMs, lastRefreshMs: nowMs,
                               confirmedHeldMs: 0, longFired: false });
        for (const fn of handlers.touch) fn({ ...pixel });
        return true;
      },
      // Señal de vida del dedo (el esclavo repite el pulsado):
      // refresca sin disparar on_touch otra vez.
      refresh(pixelId) {
        const entry = pressed.get(pixelId);
        if (!entry) return false;
        entry.lastRefreshMs = nowMs;
        entry.confirmedHeldMs = nowMs - entry.startMs;
        return true;
      },
      release(pixelId) {
        const pixel = pixels.find((p) => p.id === pixelId);
        if (!pixel) return false;
        const entry = pressed.get(pixelId);
        pressed.delete(pixelId);
        const heldMs = entry ? nowMs - entry.startMs : 0;
        for (const fn of handlers.release) fn({ ...pixel }, heldMs);
        return true;
      },
      neighbor(event) {
        for (const fn of handlers.neighbor) fn(event);
      },
      setModules(nextModules) {
        const before = new Set(modules.map((mod) => mod.type));
        modules = (nextModules || []).map((mod) => ({ ...mod }));
        const after = new Set(modules.map((mod) => mod.type));
        const names = { bateria: 'battery', sonido: 'sound', radio: 'radio', presencia: 'presence' };
        if (!after.has('presencia')) presenceLevel = 0;
        for (const type of Object.keys(names)) {
          if (before.has(type) !== after.has(type)) {
            for (const fn of handlers.capability) fn(names[type], after.has(type));
          }
        }
      },
      motion(level) {
        if (!modules.some((mod) => mod.type === 'presencia')) return false;
        presenceLevel = Math.max(0, Math.min(1, level == null ? 1 : level));
        for (const fn of motionHandlers) fn(presenceLevel);
        return true;
      },
      setPower(nextPower) {
        power = { ...power, ...(nextPower || {}) };
      },
      tick(nextNowMs) {
        nowMs = nextNowMs;
        // Toque largo derivado: dispara con el dedo aún puesto.
        for (const [id, entry] of pressed) {
          if (entry.longFired || nowMs - entry.startMs < LONG_TOUCH_MS) continue;
          // Sin confirmación del esclavo de >=600 ms no hay toque
          // largo: un refresco de 400 ms sigue fresco a los 600 ms
          // aunque la pieza se retirara a los 401 ms (borrado
          // fantasma). La frescura sola no basta.
          if (entry.confirmedHeldMs < LONG_TOUCH_MS) continue;
          if (nowMs - entry.lastRefreshMs > TOUCH_FRESH_MS) continue;
          entry.longFired = true;
          const pixel = pixels.find((p) => p.id === id);
          if (pixel) {
            for (const fn of handlers.longTouch) fn({ ...pixel }, nowMs - entry.startMs);
          }
        }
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
