/*
 * Laboratorio de interacción de un solo píxel. Prototipo de UX, no firmware.
 * Tiempo monotónico en ms; sin DOM, red, batería ni sonido.
 */
(function (global) {
  'use strict';
  const DOUBLE_MS = 280;
  const MIN_TOUCH_MS = 35;
  const POWER_MS = 1500; // Umbral experimental, no el on_long_touch de Lua.
  const FLASH_MS = 170;
  // Los colores de catálogo identifican apps; las señales internas usan otra paleta.
  const PALETTE = ['#fff0c2', '#ff9ea9', '#b4e5ff', '#e7c7ff', '#a7f3b4'];
  const SIGNAL = Object.freeze({ timer: '#ffcf65', minutes: '#a4e7ff', tens: '#c0a3ff',
    metro: '#ad8bff', reflex: '#22c55e' });
  const APPS = Object.freeze([
    Object.freeze({ id: 'temporizador', name: 'Temporizador', color: '#ff6d00' }),
    Object.freeze({ id: 'lampara', name: 'Lámpara', color: '#ff00b8' }),
    Object.freeze({ id: 'cronometro', name: 'Cronómetro', color: '#0066ff' }),
    Object.freeze({ id: 'metronomo', name: 'Metrónomo', color: '#00b3b0' }),
    Object.freeze({ id: 'reflejos', name: 'Reflejos', color: '#c7f000' }),
    Object.freeze({ id: 'expresiones', name: 'Expresiones', color: '#ffffff' })
  ]);
  const OFF = '#000000', OK = '#ffffff', NO = '#ef4444';
  const mod = (x, y) => ((x % y) + y) % y;
  const pulse = (elapsed, period, on, color) => mod(elapsed, period) < on ? color : OFF;
  // Cero tiene un pulso largo; los positivos tienen n pulsos cortos y una pausa.
  function countSegments(n, color) {
    if (n === 0) return [[650, color], [350, OFF]];
    return Array.from({ length: n }, () => [[FLASH_MS, color], [180, OFF]]).flat()
      .concat([[650, OFF]]);
  }
  function pattern(segments, elapsed) {
    const total = segments.reduce((sum, s) => sum + s[0], 0);
    let at = mod(elapsed, total);
    for (const [duration, color] of segments) {
      if (at < duration) return color;
      at -= duration;
    }
    return OFF;
  }

  // Keyframes RGB interpolados: una secuencia es expresiva sin inventar
  // movimientos físicos. No se repiten destellos brillantes a más de 3 Hz.
  function mix(a, b, fraction) {
    const f = Math.max(0, Math.min(1, fraction));
    const rgb = [1, 3, 5].map(i => {
      const start = parseInt(a.slice(i, i + 2), 16);
      const end = parseInt(b.slice(i, i + 2), 16);
      return Math.round(start + (end - start) * f).toString(16).padStart(2, '0');
    });
    return '#' + rgb.join('');
  }
  function gradient(stops, elapsed) {
    const t = mod(elapsed, stops[stops.length - 1][0]);
    for (let i = 1; i < stops.length; i++) {
      if (t < stops[i][0]) {
        const [start, color] = stops[i - 1], [end, next] = stops[i];
        return mix(color, next, (t - start) / (end - start));
      }
    }
    return stops[0][1];
  }
  const EXPRESSIONS = Object.freeze([
    Object.freeze({ id: 'temblor', name: 'Inquietud', kind: 'emocion', light: t => gradient([
      [0, '#4d0000'], [160, '#ff2020'], [380, '#4d0000'],
      [530, '#c80000'], [760, '#4d0000'], [940, '#ff2020'], [1300, '#4d0000']
    ], t) }),
    Object.freeze({ id: 'respiracion', name: 'Esperanza', kind: 'emocion', light: t =>
      mix('#03103c', '#348bff', (1 - Math.cos(mod(t, 3600) / 3600 * Math.PI * 2)) / 2) }),
    Object.freeze({ id: 'explosion', name: 'Alegría', kind: 'emocion', light: t => gradient([
      [0, OFF], [110, '#72ff25'], [700, '#0f4f04'], [1100, OFF], [2300, OFF]
    ], t) }),
    Object.freeze({ id: 'parpadeo', name: 'Llamada', kind: 'interfaz', light: t => pulse(t, 1000, 330, '#008cff') }),
    Object.freeze({ id: 'duda', name: 'Duda', kind: 'emocion', light: t => gradient([
      [0, '#ffa000'], [760, '#8654ff'], [1300, '#20c8ad'], [2000, '#8654ff'], [2820, '#ffa000']
    ], t) }),
    Object.freeze({ id: 'tension', name: 'Mal humor', kind: 'emocion', light: t => gradient([
      [0, '#e01010'], [2000, '#fff030'], [4000, '#e01010']
    ], t) }),
    Object.freeze({ id: 'estallido', name: 'Sorpresa', kind: 'emocion', light: t => gradient([
      [0, OFF], [1800, '#1260ff'], [1960, '#ff1010'], [2240, '#420000'], [2800, OFF], [3800, OFF]
    ], t) }),
    Object.freeze({ id: 'pregunta', name: 'Pregunta', kind: 'interfaz', light: t => pattern([
      [180, '#805100'], [220, OFF], [430, '#ffbe35'], [1170, OFF]
    ], t) }),
    Object.freeze({ id: 'ocupado', name: 'Pensando', kind: 'interfaz', light: t => gradient([
      [0, '#160b2e'], [1500, '#b47eff'], [1800, '#160b2e'], [2300, '#160b2e']
    ], t) }),
    Object.freeze({ id: 'aceptado', name: 'Aceptado', kind: 'interfaz', light: t =>
      pulse(t, 2300, 130, OK) }),
    Object.freeze({ id: 'rechazo', name: 'Rechazado', kind: 'interfaz', light: t => pattern([
      [130, NO], [220, OFF], [130, NO], [1820, OFF]
    ], t) }),
    Object.freeze({ id: 'alarma', name: 'Alarma', kind: 'interfaz', light: t =>
      pulse(t, 400, 180, NO) }),
    Object.freeze({ id: 'progreso', name: 'Progreso', kind: 'interfaz', light: t =>
      mix('#082a31', '#40e1e8', (Math.floor(mod(t, 3600) / 600) + 1) / 6) }),
    Object.freeze({ id: 'listo', name: 'Listo', kind: 'interfaz', light: () => '#22c55e' })
  ]);

  class Gestures {
    constructor(emit) { this.emit = emit; this.held = null; this.pending = null; }
    tick(now) {
      if (this.held && !this.held.long && now - this.held.at >= POWER_MS) {
        this.held.long = true;
        this.pending = null;
        this.emit('power', this.held.at + POWER_MS);
      }
      if (!this.held && this.pending && now >= this.pending.at + DOUBLE_MS) {
        const first = this.pending;
        this.pending = null;
        this.emit('click', first.at, first.context);
      }
    }
    down(now, context) {
      if (this.held) return; // Un único dedo; no autorrepetición.
      this.tick(now);
      this.held = { at: now, context, second: this.pending !== null, long: false };
    }
    up(now) {
      if (!this.held) return;
      this.tick(now); // Importante si no hubo frames durante la pulsación.
      const held = this.held;
      this.held = null;
      if (held.long) return; // Encender/apagar nunca llega a las apps.
      if (now - held.at < MIN_TOUCH_MS) { this.tick(now); return; }
      if (held.second && this.pending) {
        const first = this.pending;
        this.pending = null;
        this.emit('double', first.at, first.context);
      } else {
        this.pending = { at: held.at, context: held.context };
        this.tick(now);
      }
    }
    cancel() { this.held = null; this.pending = null; }
  }

  class SinglePixel {
    constructor({ lastApp, saveLast = () => {}, random = Math.random } = {}) {
      this.selected = Math.max(0, APPS.findIndex(app => app.id === lastApp));
      this.last = this.selected;
      this.saveLast = saveLast;
      this.random = random;
      this.mode = 'menu'; // El prototipo se presenta encendido; nunca autoejecuta.
      this.app = null;
      this.state = null;
      this.since = 0;
      this.now = 0;
      this.feedback = null;
      this.gestures = new Gestures((gesture, pressAt, context) => this.handle(gesture, pressAt, context));
    }
    down(now) {
      this.tick(now);
      // Capturar después de avanzar el reloj hasta el inicio del toque,
      // pero antes de esperar la clasificación de clic/doble. La máquina
      // puede alcanzar un vencimiento durante esa espera y seguir mostrando
      // el estado real; la acción se decide con el contexto original.
      const context = this.mode === 'running' && this.state
        ? { app: this.app, state: { ...this.state } } : null;
      this.gestures.down(now, context);
    }
    up(now) { this.tick(now); this.gestures.up(now); }
    cancel() { this.gestures.cancel(); }
    tick(now) {
      // La UI usa performance.now(); pruebas con reloj manual. Sin tiempo inverso.
      if (!Number.isFinite(now) || now < this.now) throw new RangeError('Reloj no monotónico');
      this.now = now;
      this.advanceApp(now);
      this.gestures.tick(now);
    }
    advanceApp(now) {
      const s = this.state;
      if (this.mode !== 'running' || !s) return;
      if (this.app === 'temporizador' && s.phase === 'running' && now >= s.ends) {
        s.phase = 'alarm'; s.since = s.ends;
      }
      if (this.app === 'cronometro' && s.phase === 'running' &&
          s.elapsed + now - s.started >= 599000) {
        s.phase = 'paused'; s.elapsed = 599000; s.since = now;
      }
      if (this.app === 'reflejos' && s.phase === 'wait' && now >= s.greenAt) {
        s.phase = 'green';
      }
      if (this.app === 'reflejos' && s.phase === 'green' && now >= s.greenAt + 10000) {
        const press = this.gestures.pending || this.gestures.held;
        // No perder una respuesta iniciada antes del límite mientras se clasifica.
        if (!press || press.at >= s.greenAt + 10000) { s.phase = 'miss'; s.since = now; }
      }
    }
    ack(ok = true) { this.feedback = { at: this.now, ok }; }
    handle(gesture, at, context) {
      if (gesture === 'power') {
        this.feedback = null;
        this.state = null; this.app = null;
        if (this.mode === 'off') {
          this.mode = 'menu'; this.selected = this.last;
        } else this.mode = 'off';
        this.since = this.now;
        return;
      }
      if (this.mode === 'off') return;
      if (this.mode === 'menu') {
        if (gesture === 'click') {
          this.selected = (this.selected + 1) % APPS.length;
          this.since = this.now;
        } else {
          this.startApp();
        }
        return;
      }
      const s = this.state;
      // Las transiciones automáticas no cambian la intención de una
      // pulsación que ya empezó. El segundo toque no sustituye el contexto
      // del primero; un largo o una cancelación lo descarta por completo.
      const before = context && context.app === this.app ? context.state : s;
      if (this.app === 'temporizador') {
        if (before.phase === 'edit') {
          if (gesture === 'click') { s.minutes = s.minutes % 9 + 1; s.since = this.now; }
          else { s.phase = 'running'; s.ends = this.now + s.minutes * 60000; this.ack(); }
        } else if (before.phase === 'alarm' || gesture === 'double') {
          s.phase = 'edit'; s.since = this.now; this.ack();
        } else {
          const left = Math.max(0, before.ends - at);
          if (left + 60000 <= 9 * 60000) {
            // Añadir al plazo absoluto, incluso si pasó a alarma durante
            // la ventana. No sumar al instante de resolución del gesto.
            s.ends = before.ends + 60000;
            s.phase = this.now < s.ends ? 'running' : 'alarm';
            if (s.phase === 'alarm') s.since = s.ends;
            this.ack();
          } else this.ack(false);
        }
      } else if (this.app === 'lampara') {
        if (gesture === 'click') s.on = !s.on;
        else { s.color = (s.color + 1) % PALETTE.length; s.on = true; }
      } else if (this.app === 'cronometro') {
        if (gesture === 'double') {
          s.elapsed = 0; s.phase = 'paused'; s.since = this.now; this.ack();
        } else if (before.phase === 'running') {
          s.elapsed = Math.min(599000, before.elapsed + Math.max(0, at - before.started));
          s.phase = 'paused'; s.since = this.now;
        } else {
          s.elapsed = before.elapsed >= 599000 ? 0 : before.elapsed;
          s.phase = 'running'; s.started = at;
          this.advanceApp(this.now);
        }
      } else if (this.app === 'metronomo') {
        if (gesture === 'double') {
          s.running = !s.running; s.beatAt = this.now; s.lastTap = null;
        } else {
          // Usar el tiempo del down, no la demora de reconocimiento del click.
          const interval = s.lastTap === null ? 0 : at - s.lastTap;
          if (interval >= 333 && interval <= 1500) {
            s.bpm = Math.max(40, Math.min(180, Math.round(60000 / interval)));
          }
          s.lastTap = at; s.beatAt = at;
          if (!s.running) s.previewUntil = this.now + 180;
        }
      } else if (this.app === 'expresiones') {
        if (gesture === 'click') s.index = (s.index + 1) % EXPRESSIONS.length;
        s.since = this.now; // Clic elige; doble vuelve a representar la misma señal.
      } else if (this.app === 'reflejos') {
        if (['ready', 'result', 'early', 'miss'].includes(s.phase)) {
          if (gesture === 'double') this.newRound();
          return;
        }
        // El tiempo de reacción es el instante de tocar, no el de clasificar.
        // Incluso si la luz cambió mientras se esperaba el segundo toque.
        if (at < s.greenAt) { s.phase = 'early'; s.since = this.now; }
        else if (at < s.greenAt + 10000) {
          s.ms = Math.round(at - s.greenAt);
          s.score = s.ms <= 200 ? 5 : s.ms <= 300 ? 4 : s.ms <= 450 ? 3 : s.ms <= 650 ? 2 : 1;
          s.phase = 'result'; s.since = this.now;
        } else { s.phase = 'miss'; s.since = this.now; }
      }
    }
    startApp() {
      const id = APPS[this.selected].id;
      this.mode = 'running'; this.app = id; this.last = this.selected;
      // Únicamente al confirmar. Selecciones no ejecutadas no pisan la anterior.
      this.saveLast(id);
      this.since = this.now;
      if (id === 'temporizador') this.state = { phase: 'edit', minutes: 1, since: this.now };
      if (id === 'lampara') this.state = { on: false, color: 0 };
      if (id === 'cronometro') this.state = { phase: 'paused', elapsed: 0, since: this.now };
      if (id === 'metronomo') this.state = { running: false, bpm: 120, lastTap: null, previewUntil: 0, beatAt: this.now };
      if (id === 'reflejos') this.state = { phase: 'ready', since: this.now };
      if (id === 'expresiones') this.state = { index: 0, since: this.now };
      this.ack();
    }
    newRound() {
      this.state = { phase: 'wait', greenAt: this.now + 1200 + Math.floor(this.random() * 2400), since: this.now };
    }
    light() {
      if (this.mode === 'off') return OFF;
      if (this.feedback) {
        const elapsed = this.now - this.feedback.at;
        if (this.feedback.ok && elapsed < 130) return OK;
        if (!this.feedback.ok && elapsed < 480) return pattern([[130, NO], [220, OFF], [130, NO]], elapsed);
      }
      if (this.mode === 'menu') {
        return APPS[this.selected].color;
      }
      const s = this.state, now = this.now;
      if (this.app === 'temporizador') {
        if (s.phase === 'edit') return pattern(countSegments(s.minutes, SIGNAL.timer), now - s.since);
        if (s.phase === 'alarm') return pulse(now - s.since, 400, 180, NO);
        return pulse(s.ends - now, 2000, 1000, SIGNAL.timer);
      }
      if (this.app === 'lampara') return s.on ? PALETTE[s.color] : OFF;
      if (this.app === 'cronometro') {
        if (s.phase === 'running') return pulse(now - s.started, 1000, 200, SIGNAL.minutes);
        const sec = Math.floor(s.elapsed / 1000);
        const digits = [[Math.floor(sec / 60), SIGNAL.minutes], [Math.floor(sec % 60 / 10), SIGNAL.tens], [sec % 10, OK]];
        return pattern(digits.flatMap(([n, color]) => countSegments(n, color)), now - s.since);
      }
      if (this.app === 'metronomo') return s.running
        ? pulse(now - s.beatAt, 60000 / s.bpm, 90, SIGNAL.metro)
        : now < s.previewUntil ? SIGNAL.metro : pulse(now - this.since, 2000, 90, SIGNAL.metro);
      if (this.app === 'expresiones') return EXPRESSIONS[s.index].light(now - s.since);
      if (this.app === 'reflejos') {
        if (s.phase === 'ready') return pulse(now - s.since, 1600, 500, SIGNAL.reflex);
        if (s.phase === 'wait') return OFF;
        if (s.phase === 'green') return SIGNAL.reflex;
        if (s.phase === 'result') return pattern(countSegments(s.score, SIGNAL.reflex), now - s.since);
        return pulse(now - s.since, 600, 150, NO);
      }
      return OFF;
    }
    snapshot() {
      return { mode: this.mode, selected: APPS[this.selected], app: this.app, state: this.state ? { ...this.state } : null,
        color: this.light(), now: this.now,
        expression: this.app === 'expresiones' && this.state ? EXPRESSIONS[this.state.index].name : null };
    }
  }

  const api = { SinglePixel, Gestures, APPS, EXPRESSIONS, DOUBLE_MS, MIN_TOUCH_MS, POWER_MS, countSegments, pattern };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.TacMagSinglePixel = api;
})(typeof window !== 'undefined' ? window : globalThis);
