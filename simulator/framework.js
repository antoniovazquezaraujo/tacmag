/*
 * TacMag framework v0 (simulador)
 *
 * Primera implementación de la API pública propuesta en docs/historia/api-v0.md.
 * Las aplicaciones se definen con defineApp y reciben un ctx por píxel.
 */
(function (global) {
  'use strict';

  function defineApp(definition) {
    if (!definition || !definition.id) throw new Error('defineApp requiere id');
    return Object.freeze({ version: '0.1.0', ...definition });
  }

  function lightOff() {
    return { on: false, color: '#000000', brightness: 0 };
  }

  function lightColor(color, options) {
    const brightness = options && options.brightness !== undefined ? options.brightness : 1;
    return { on: brightness > 0, color, brightness };
  }

  function createLight(nowMs) {
    return {
      off: lightOff,
      color: lightColor,
      preset(name, sinceMs) {
        const elapsed = Math.max(0, nowMs - (sinceMs || 0));
        if (name === 'off') return lightOff();
        if (name === 'warm') return lightColor('#fbbf24');
        if (name === 'breathe') {
          const phase = (elapsed % 2400) / 2400;
          const brightness = 0.15 + 0.8 * (0.5 - 0.5 * Math.cos(phase * Math.PI * 2));
          return { on: true, color: '#22d3ee', brightness };
        }
        if (name === 'sos') {
          const segments = [
            [180, true], [180, false], [180, true], [180, false], [180, true], [540, false],
            [540, true], [180, false], [540, true], [180, false], [540, true], [540, false],
            [180, true], [180, false], [180, true], [180, false], [180, true], [1200, false]
          ];
          const total = segments.reduce((sum, segment) => sum + segment[0], 0);
          let cursor = elapsed % total;
          let on = false;
          for (const [duration, lit] of segments) {
            if (cursor < duration) { on = lit; break; }
            cursor -= duration;
          }
          return on ? lightColor('#f59e0b') : lightOff();
        }
        if (name === 'traffic') {
          const colors = ['#ef4444', '#f59e0b', '#22c55e'];
          return lightColor(colors[Math.floor(elapsed / 700) % colors.length]);
        }
        return lightOff();
      }
    };
  }

  const api = { defineApp, createLight };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.TacMagFramework = api;
})(typeof window !== 'undefined' ? window : globalThis);
