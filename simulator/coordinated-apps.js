'use strict';

/*
 * Aplicaciones coordinadas de ejemplo.
 * En el producto real esta lógica vivirá en Lua en el maestro; aquí se
 * escribe en JavaScript contra la misma API `tacmag` para probarla en el
 * simulador sin intérprete Lua todavía.
 */
(function (global) {
  function tresEnRaya(tacmag) {
    let board = Array(9).fill(0);
    let turn = 'X';
    let winner = null;
    const lines = [
      [0, 1, 2], [3, 4, 5], [6, 7, 8],
      [0, 3, 6], [1, 4, 7], [2, 5, 8],
      [0, 4, 8], [2, 4, 6]
    ];

    function checkWinner() {
      for (const line of lines) {
        const a = board[line[0]];
        if (a !== 0 && a === board[line[1]] && a === board[line[2]]) return a;
      }
      return board.every((cell) => cell !== 0) ? 'draw' : null;
    }

    function render() {
      for (const pixel of tacmag.pixels()) {
        const cell = tacmag.region_index(pixel, 0, 0, 3, 3);
        if (cell == null) tacmag.off(pixel);
        else if (board[cell] === 'X') tacmag.light(pixel, '#22d3ee');
        else if (board[cell] === 'O') tacmag.light(pixel, '#f472b6');
        else tacmag.light(pixel, '#334155', 0.25);
      }
    }

    tacmag.on_touch((pixel) => {
      if (winner != null) {
        board = Array(9).fill(0);
        turn = 'X';
        winner = null;
        render();
        return;
      }
      const cell = tacmag.region_index(pixel, 0, 0, 3, 3);
      if (cell == null || board[cell] !== 0) return;
      board[cell] = turn;
      winner = checkWinner();
      if (winner == null) turn = turn === 'X' ? 'O' : 'X';
      render();
    });
    tacmag.on_shape(render);
    render();

    return {
      state() {
        return { board: [...board], turn, winner };
      }
    };
  }

  function intelliLamp(tacmag) {
    const modes = ['off', 'warm', 'breathe', 'sos', 'traffic'];
    let mode = 0;
    function render() {
      const pixel = tacmag.pixels()[0];
      if (pixel) tacmag.pattern(pixel, modes[mode]);
    }
    tacmag.on_touch(() => {
      mode = (mode + 1) % modes.length;
      render();
    });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ mode: modes[mode] }) };
  }

  function letras(tacmag, initialText) {
    let text = initialText || 'HOLA';
    let offset = 0;
    function render() { tacmag.text(text, offset, '#4ade80'); }
    tacmag.every(220, () => { offset += 1; render(); });
    tacmag.on_shape(render);
    render();
    return {
      setText(nextText) { text = nextText || 'HOLA'; offset = 0; render(); },
      state: () => ({ text, offset })
    };
  }


  // --- Aplicaciones de ejemplo nuevas: espejo JS de simulator/lua/*.lua ---
  // En Lua el azar es math.random (sin entropía de tacmag) y las
  // coordenadas son relativas a la forma; aquí tacmag.random y
  // coordenadas absolutas de la rejilla, así que se pasa a local.
  function localXY(tacmag, pixel) {
    const s = tacmag.shape();
    return { x: pixel.x - s.min_x, y: pixel.y - s.min_y };
  }
  function pixelLocal(tacmag, x, y) {
    const s = tacmag.shape();
    return tacmag.pixels().find((p) => p.x - s.min_x === x && p.y - s.min_y === y) || null;
  }

  function reloj(tacmag) {
    let hour = 12; let minute = 0; let second = 0; let showHours = true;
    const pad = (n) => String(n).padStart(2, '0');
    function render() {
      if (showHours) tacmag.text(pad(hour), 0, '#22d3ee');
      else tacmag.text(pad(minute), 0, '#4ade80');
    }
    tacmag.every(1000, () => {
      second += 1;
      if (second >= 60) {
        second = 0; minute += 1;
        if (minute >= 60) { minute = 0; hour = (hour + 1) % 24; }
        render();
      }
    });
    tacmag.every(2000, () => { showHours = !showHours; render(); });
    tacmag.on_touch((pixel) => {
      const s = tacmag.shape();
      if (localXY(tacmag, pixel).x * 2 < s.width) {
        hour = (hour + 1) % 24; showHours = true;
      } else {
        minute = (minute + 1) % 60; second = 0; showHours = false;
      }
      render();
    });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ hour, minute, showHours }) };
  }

  function temporizador(tacmag) {
    let remaining = 0; let total = 0; let running = false; let alarm = false;
    function render() {
      if (alarm) {
        for (const pixel of tacmag.pixels()) tacmag.blink(pixel, '#ef4444', 500);
        return;
      }
      const label = remaining > 99 ? String(Math.ceil(remaining / 60)) : String(remaining);
      tacmag.text(label, 0, running ? '#f59e0b' : '#e2e8f0');
      const s = tacmag.shape();
      if (s.height >= 6 && total > 0) {
        const filled = Math.round(s.width * remaining / total);
        for (let x = 0; x < s.width; x += 1) {
          const pixel = pixelLocal(tacmag, x, s.height - 1);
          if (pixel) {
            if (x < filled) tacmag.light(pixel, '#f59e0b');
            else tacmag.off(pixel);
          }
        }
      }
    }
    tacmag.every(1000, () => {
      if (!running || alarm) return;
      remaining -= 1;
      if (remaining <= 0) {
        remaining = 0; running = false; alarm = true;
        tacmag.sound.note(880, 400, 1);
      }
      render();
    });
    tacmag.on_touch((pixel) => {
      if (alarm) { alarm = false; total = 0; render(); return; }
      const s = tacmag.shape();
      if (localXY(tacmag, pixel).x * 2 < s.width) {
        remaining = Math.min(remaining + 30, 600);
        total = remaining; running = false;
      } else if (remaining > 0) running = !running;
      render();
    });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ remaining, running, alarm }) };
  }

  function dado(tacmag) {
    const pips = [[5], [1, 9], [1, 5, 9], [1, 3, 7, 9],
      [1, 3, 5, 7, 9], [1, 3, 4, 6, 7, 9]];
    let face = 1; let rolling = 0;
    function render() {
      const s = tacmag.shape();
      const ox = Math.max(0, Math.floor((s.width - 3) / 2));
      const oy = Math.max(0, Math.floor((s.height - 3) / 2));
      for (const pixel of tacmag.pixels()) {
        const cell = tacmag.region_index(pixel, ox, oy, 3, 3);
        if (cell != null && pips[face - 1].includes(cell + 1)) {
          tacmag.light(pixel, '#e2e8f0');
        } else tacmag.off(pixel);
      }
    }
    tacmag.every(90, () => {
      if (rolling <= 0) return;
      rolling -= 1;
      face = tacmag.random(1, 6);
      render();
    });
    tacmag.on_touch(() => { if (rolling === 0) rolling = 8; });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ face, rolling }) };
  }

  function semaforo(tacmag) {
    let state = 'green'; let elapsed = 0; let pedestrian = false;
    const durations = { green: 4000, amber: 1000, red: 4000 };
    const next = { green: 'amber', amber: 'red', red: 'green' };
    const colors = { red: '#ef4444', amber: '#f59e0b', green: '#22c55e' };
    const order = ['red', 'amber', 'green'];
    function render() {
      const s = tacmag.shape();
      for (const pixel of tacmag.pixels()) {
        const band = Math.min(3, Math.floor(localXY(tacmag, pixel).y * 3 / s.height) + 1);
        const lamp = order[band - 1];
        tacmag.light(pixel, colors[lamp], lamp === state ? 1 : 0.08);
      }
      if (pedestrian) {
        const corner = pixelLocal(tacmag, 0, 0);
        if (corner) tacmag.light(corner, '#ffffff');
      }
    }
    tacmag.every(100, () => {
      elapsed += 100;
      let limit = durations[state];
      if (state === 'green' && pedestrian) limit = Math.min(limit, 500);
      if (elapsed >= limit) {
        state = next[state]; elapsed = 0;
        if (state === 'red') pedestrian = false;
        render();
      }
    });
    tacmag.on_touch(() => { pedestrian = true; render(); });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ state, pedestrian }) };
  }

  function dibujo(tacmag) {
    const palette = [null, '#22d3ee', '#f472b6', '#4ade80', '#f59e0b'];
    const canvas = new Map();
    const held = new Set();
    let brush = 1; // cian
    let lastReleaseId = null;
    let lastReleaseMs = -1000;
    const SLIDE_GRACE_MS = 150; // soltar puede llegar antes que pulsar
    function render() {
      for (const pixel of tacmag.pixels()) {
        const { x, y } = localXY(tacmag, pixel);
        const color = palette[canvas.get(`${x},${y}`) || 0];
        if (color) tacmag.light(pixel, color);
        else tacmag.off(pixel);
      }
    }
    tacmag.on_touch((pixel) => {
      const { x, y } = localXY(tacmag, pixel);
      const key = `${x},${y}`;
      const sliding = [...held].some((id) => id !== pixel.id)
        || (lastReleaseId !== null && lastReleaseId !== pixel.id
            && tacmag.now_ms() - lastReleaseMs <= SLIDE_GRACE_MS);
      if (sliding) {
        canvas.set(key, brush); // deslizando: pintar con el pincel
      } else {
        canvas.set(key, ((canvas.get(key) || 0) + 1) % palette.length);
        brush = canvas.get(key);
      }
      held.add(pixel.id);
      render();
    });
    tacmag.on_release((pixel) => {
      held.delete(pixel.id);
      lastReleaseId = pixel.id;
      lastReleaseMs = tacmag.now_ms();
    });
    tacmag.on_long_touch(() => { canvas.clear(); render(); });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ painted: [...canvas.values()].filter((v) => v > 0).length }) };
  }

  function simon(tacmag) {
    // Como el juguete real: en reposo todo negro; cada cuadrante se
    // enciende al pulsarlo y se apaga al soltarlo.
    const colors = ['#ef4444', '#22c55e', '#3b82f6', '#f59e0b'];
    const notes = [330, 392, 494, 587];
    let sequence = []; let phase = 'idle';
    let playIndex = 0; let showing = false; let inputIndex = 0;
    let attract = 1; let attractOn = true;
    const held = new Map(); // pixel.id -> cuadrante pulsado
    let pending = null; // 'next' | 'over', se aplica al soltar
    let failFlash = false;
    function quadrant(pixel) {
      const s = tacmag.shape();
      const { x, y } = localXY(tacmag, pixel);
      return (x * 2 >= s.width ? 1 : 0) + (y * 2 >= s.height ? 2 : 0) + 1;
    }
    // Los cuatro cuadrantes deben tener al menos un píxel: con una
    // forma en L (3 arriba + 1) la secuencia podría pedir el
    // cuadrante que físicamente no existe.
    function quadrantsComplete() {
      const seen = new Set(tacmag.pixels().map(quadrant));
      return [1, 2, 3, 4].every((q) => seen.has(q));
    }
    function render(flash) {
      for (const pixel of tacmag.pixels()) {
        const q = quadrant(pixel);
        if (failFlash) tacmag.light(pixel, '#ef4444');
        else if (q === flash || [...held.values()].includes(q)) {
          tacmag.light(pixel, colors[q - 1]);
        } else tacmag.off(pixel);
      }
    }
    function startPlayback() {
      phase = 'playback'; playIndex = 0; showing = false; render(null);
    }
    tacmag.every(400, () => {
      if (phase === 'idle') {
        if (attractOn) { attractOn = false; render(null); }
        else { attract = attract % 4 + 1; attractOn = true; render(attract); }
        return;
      }
      if (phase !== 'playback') return;
      if (showing) {
        showing = false; playIndex += 1; render(null);
        if (playIndex >= sequence.length) { phase = 'input'; inputIndex = 0; }
      } else {
        showing = true;
        const q = sequence[playIndex];
        render(q);
        tacmag.sound.note(notes[q - 1], 250, 1);
      }
    });
    tacmag.on_touch((pixel) => {
      if (phase === 'idle' || phase === 'over') {
        if (failFlash || !quadrantsComplete()) return;
        sequence = [tacmag.random(1, 4)];
        startPlayback();
        return;
      }
      if (phase !== 'input' || pending) return;
      const q = quadrant(pixel);
      held.set(pixel.id, q);
      render(null); // encendido mientras se mantiene pulsado
      tacmag.sound.note(notes[q - 1], 200, 1);
      if (q !== sequence[inputIndex]) { pending = 'over'; return; }
      inputIndex += 1;
      if (inputIndex >= sequence.length) pending = 'next';
    });
    tacmag.on_release((pixel) => {
      if (!held.has(pixel.id)) return;
      held.delete(pixel.id);
      if (held.size > 0) { render(null); return; }
      if (pending === 'over') {
        pending = null; phase = 'over'; failFlash = true; render(null);
        tacmag.after(600, () => {
          failFlash = false;
          if (phase === 'over') render(null);
        });
      } else if (pending === 'next') {
        pending = null;
        sequence.push(tacmag.random(1, 4));
        phase = 'playback'; playIndex = -1; showing = true; render(null);
      } else render(null);
    });
    tacmag.on_shape(() => {
      if (!quadrantsComplete() && phase !== 'idle') {
        // Forma imposible a mitad de partida: a reposo, sin pedir
        // un cuadrante inexistente.
        phase = 'idle'; sequence = []; pending = null;
        failFlash = false; held.clear();
      }
      render(phase === 'idle' && attractOn ? attract : null);
    });
    render(attract);
    return { state: () => ({ phase, length: sequence.length, valid: quadrantsComplete(),
      sequence: [...sequence], attract, held: held.size }) };
  }

  function metronomo(tacmag) {
    let bpm = 60; let beat = 0; let nextBeat = null;
    const interval = () => Math.floor(60000 / bpm);
    function render() {
      tacmag.text(String(bpm), 0, '#e2e8f0');
      const s = tacmag.shape();
      if (s.width > 1) {
        const span = s.width - 1;
        let pos = beat % (2 * span);
        if (pos > span) pos = 2 * span - pos;
        const pixel = pixelLocal(tacmag, pos, 0);
        if (pixel) tacmag.light(pixel, beat % 4 === 0 ? '#ef4444' : '#22d3ee');
      }
    }
    tacmag.every(25, () => {
      const now = tacmag.now_ms();
      if (nextBeat == null) nextBeat = now + interval();
      if (now >= nextBeat) {
        beat += 1;
        nextBeat += interval();
        if (now >= nextBeat) nextBeat = now + interval();
        tacmag.sound.note(beat % 4 === 0 ? 1200 : 800, 60, 1);
        render();
      }
    });
    tacmag.on_touch((pixel) => {
      const s = tacmag.shape();
      if (localXY(tacmag, pixel).x * 2 < s.width) bpm = Math.max(40, bpm - 5);
      else bpm = Math.min(180, bpm + 5);
      render();
    });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ bpm, beat }) };
  }

  function presencia(tacmag) {
    // Espejo de presencia.lua: apagado en reposo con módulo;
    // movimiento enciende 30 s y funde los últimos 5 s. Sin
    // módulo degrada a ambiente tenue permanente.
    const colors = [[255,150,80],[240,100,110],[150,110,220],[90,190,210],[140,220,140]];
    let phase = 0; let lastMs = null; let offAt = null;
    let hasPresence = tacmag.presence.available();
    function colorAt(p) {
      const n = colors.length;
      const i = ((Math.floor(p) % n) + n) % n;
      const f = p - Math.floor(p); const t = f * f * (3 - 2 * f);
      const a = colors[i]; const b = colors[(i + 1) % n];
      return a.map((v, k) => v + (b[k] - v) * t);
    }
    function envelope(now) {
      if (!hasPresence) return 0.35;
      if (offAt == null || now >= offAt) return 0;
      const left = offAt - now;
      return left >= 5000 ? 0.65 : 0.65 * left / 5000;
    }
    function render() {
      const level = envelope(tacmag.now_ms());
      for (const pixel of tacmag.pixels()) {
        if (level <= 0) { tacmag.off(pixel); continue; }
        const { x, y } = localXY(tacmag, pixel);
        const rgb = colorAt(phase + (x * 0.7 + y) * 0.015);
        tacmag.light(pixel, '#' + rgb.map((v) =>
          Math.round(v * level).toString(16).padStart(2, '0')).join(''));
      }
    }
    function wake(source, level) {
      offAt = tacmag.now_ms() + 30000;
      tacmag.log(`presencia ${source} ${(level == null ? 1 : level).toFixed(2)}`);
      render();
    }
    tacmag.every(250, () => {
      const now = tacmag.now_ms();
      if (lastMs != null) phase += ((now - lastMs) / 1000) / 24;
      lastMs = now;
      render();
    });
    tacmag.presence.on_motion((level) => wake('movimiento', level));
    tacmag.on_capability((cap, present) => {
      if (cap !== 'presence') return;
      hasPresence = present; offAt = null;
      tacmag.log(`presencia modulo ${present ? 'si' : 'no'}`);
      render();
    });
    tacmag.on_touch(() => { if (hasPresence) wake('toque', 1); });
    tacmag.on_shape(render);
    if (!hasPresence) tacmag.log('presencia sin modulo: ambiente tenue permanente');
    render();
    return { state: () => ({ hasPresence,
      on: envelope(tacmag.now_ms()) > 0,
      level: envelope(tacmag.now_ms()), offAt }) };
  }


  const api = { tresEnRaya, intelliLamp, letras,
    reloj, temporizador, dado, semaforo, dibujo, simon, metronomo, presencia };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.TacMagCoordinatedApps = api;
})(typeof window !== 'undefined' ? window : globalThis);
