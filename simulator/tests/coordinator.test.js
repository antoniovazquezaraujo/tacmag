'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { createCoordinator } = require('../coordinator.js');
const { tresEnRaya, intelliLamp } = require('../coordinated-apps.js');
const { FONT_3X5 } = require('../model.js');

function grid(width, height) {
  const pixels = [];
  for (let y = 0; y < height; y += 1) {
    for (let x = 0; x < width; x += 1) {
      pixels.push({ id: `p-${x}-${y}`, x, y, type: x === 1 && y === 1 ? 'maestro' : 'esclavo' });
    }
  }
  return pixels;
}

test('runtime coordinado: tres en raya mantiene estado global en el maestro', () => {
  const orders = [];
  const runtime = createCoordinator({
    pixels: grid(3, 3),
    sendLight: (id, order) => orders.push({ id, ...order })
  });
  const app = tresEnRaya(runtime.tacmag);

  runtime.touch('p-0-0'); // X
  runtime.touch('p-0-0'); // ocupado: no consume turno
  runtime.touch('p-0-1'); // O
  runtime.touch('p-1-0'); // X
  runtime.touch('p-1-1'); // O
  runtime.touch('p-2-0'); // X gana la fila superior

  assert.deepEqual(app.state().board, ['X', 'X', 'X', 'O', 'O', 0, 0, 0, 0]);
  assert.equal(app.state().winner, 'X');
  assert.ok(orders.some((order) => order.id === 'p-2-0' && order.color === '#22d3ee'));

  runtime.touch('p-2-2'); // reinicia
  assert.deepEqual(app.state().board, Array(9).fill(0));
  assert.equal(app.state().turn, 'X');
});

test('runtime coordinado: IntelliLamp cambia de patrón al tocar', () => {
  const orders = [];
  const runtime = createCoordinator({
    pixels: [{ id: 'solo', x: 0, y: 0, type: 'maestro' }],
    sendLight: (id, order) => orders.push({ id, ...order })
  });
  const app = intelliLamp(runtime.tacmag);

  assert.equal(app.state().mode, 'off');
  runtime.touch('solo');
  assert.equal(app.state().mode, 'warm');
  runtime.touch('solo');
  assert.equal(app.state().mode, 'breathe');
  assert.equal(orders.at(-1).type, 'pattern');
  assert.equal(orders.at(-1).name, 'breathe');
});

test('runtime coordinado: temporizadores y forma', () => {
  const runtime = createCoordinator({ pixels: grid(2, 2) });
  let ticks = 0;
  runtime.tacmag.every(100, () => { ticks += 1; });
  runtime.tick(99);
  assert.equal(ticks, 0);
  runtime.tick(100);
  assert.equal(ticks, 1);
  assert.deepEqual(runtime.tacmag.shape(), {
    width: 2,
    height: 2,
    count: 4,
    min_x: 0,
    min_y: 0,
    is_rectangle: true
  });
});

test('adaptador: órdenes del coordinador llegan a píxeles de la malla', () => {
  const { Mesh } = require('../model.js');
  const mesh = new Mesh();
  for (let y = 0; y < 3; y += 1) {
    for (let x = 0; x < 3; x += 1) {
      mesh.addPixel(x, y, x === 1 && y === 1 ? 'maestro' : 'esclavo', `p-${x}-${y}`);
    }
  }
  const pixels = mesh.snapshot()
    .filter((node) => node.powered)
    .map((node) => ({ id: node.id, x: node.position.x, y: node.position.y, type: node.type }));
  const runtime = createCoordinator({
    pixels,
    sendLight: (id, order) => mesh.setExternalOrder(id, order)
  });
  const { tresEnRaya: appTres } = require('../coordinated-apps.js');
  appTres(runtime.tacmag);
  runtime.touch('p-0-0');
  mesh.tick(10);
  const corner = mesh.snapshot().find((node) => node.id === 'p-0-0');
  assert.equal(corner.light.on, true);
  assert.equal(corner.light.color, '#22d3ee');
});

test('runtime coordinado: capacidades y energía de módulos externos', () => {
  const events = [];
  const runtime = createCoordinator({
    pixels: grid(3, 3),
    modules: [{ id: 'bat', type: 'bateria', level: 0.5 }]
  });
  runtime.tacmag.on_capability((cap, present) => events.push([cap, present]));
  assert.equal(runtime.tacmag.sound.available(), false);
  assert.equal(runtime.tacmag.sound.note(440, 100), false);
  assert.equal(runtime.tacmag.radio.available(), false);
  assert.deepEqual(runtime.tacmag.power.sources().map((s) => s.type),
    ['usb', 'bateria']);
  runtime.setModules([
    { id: 'bat', type: 'bateria', level: 0.5 },
    { id: 'snd', type: 'sonido' }
  ]);
  assert.equal(runtime.tacmag.sound.available(), true);
  assert.deepEqual(events, [['sound', true]]);
  assert.equal(runtime.tacmag.shape().count, 9, 'el módulo no ocupa celda');
});

// --- tacmag.text: centrado (docs/historia/validacion-texto.md) ---
// Regla: texto de len*4-1 columnas x 5 filas centrado sobre la caja
// envolvente; vertical siempre, horizontal si cabe (sin scroll),
// scroll con centrado vertical si no cabe.

function litText(pixels, value, offset) {
  const last = new Map();
  const runtime = createCoordinator({
    pixels,
    font: FONT_3X5,
    sendLight: (id, order) => last.set(id, order.type)
  });
  runtime.tacmag.text(value, offset, '#4ade80');
  return pixels
    .filter((p) => last.get(p.id) === 'light')
    .map((p) => `${p.x},${p.y}`)
    .sort();
}

function expectedFromRows(rows, originX, originY) {
  const lit = [];
  rows.forEach((row, dy) => {
    [...row].forEach((cell, dx) => {
      if (cell === '1') lit.push(`${originX + dx},${originY + dy}`);
    });
  });
  return lit.sort();
}

// "HI" mide 7x5: H + separación + I.
const HI_ROWS = ['1010111', '1010010', '1110010', '1010010', '1010111'];

test('texto: corto centrado en panel 11x9, sin scroll aunque cambie offset', () => {
  const pixels = grid(11, 9);
  // origen = (floor((11-7)/2), floor((9-5)/2)) = (2, 2)
  const expected = expectedFromRows(HI_ROWS, 2, 2);
  assert.deepEqual(litText(pixels, 'HI', 0), expected);
  assert.deepEqual(litText(pixels, 'HI', 5), expected, 'offset ignorado si cabe');
  assert.deepEqual(litText(pixels, 'HI', -3), expected);
});

test('texto: forma irregular se centra por caja envolvente, huecos apagados', () => {
  // Caja envolvente 11x9 pero sin la franja derecha (salvo esquinas
  // que fijan el ancho) y sin el píxel (3,4), que caería encendido.
  const pixels = grid(11, 9).filter((p) =>
    !(p.x > 8 && !(p.x === 10 && (p.y === 0 || p.y === 8))) &&
    !(p.x === 3 && p.y === 4));
  const runtime = createCoordinator({ pixels, font: FONT_3X5 });
  assert.deepEqual(
    (({ width, height, is_rectangle }) => ({ width, height, is_rectangle }))(runtime.tacmag.shape()),
    { width: 11, height: 9, is_rectangle: false });
  const expected = expectedFromRows(HI_ROWS, 2, 2).filter((pos) => pos !== '3,4');
  assert.deepEqual(litText(pixels, 'HI', 0), expected,
    'mismo origen que el rectángulo 11x9; el hueco simplemente no se enciende');
});

test('texto: largo hace scroll pero centrado vertical en 11x9', () => {
  const pixels = grid(11, 9);
  const frame0 = litText(pixels, 'HOLA', 0); // 15 columnas > 11: no cabe
  const frame1 = litText(pixels, 'HOLA', 1);
  assert.notDeepEqual(frame1, frame0, 'el patrón se desplaza');
  for (const frame of [frame0, frame1]) {
    const ys = frame.map((pos) => Number(pos.split(',')[1]));
    assert.equal(Math.min(...ys), 2, 'origen_y = floor((9-5)/2) = 2');
    assert.equal(Math.max(...ys), 6, 'filas 0,1,7,8 apagadas');
  }
  // Offset negativo: mismo fotograma que offset + ciclo (len+3)*4 = 28.
  assert.deepEqual(litText(grid(11, 5), 'HOLA', -1),
    litText(grid(11, 5), 'HOLA', 27));
});

test('texto: ajuste exacto, paridad y recorte con alto menor que 5', () => {
  // HOLA mide 15: en 15x5 cabe justo, origen (0,0), sin scroll.
  const exact = litText(grid(15, 5), 'HOLA', 0);
  assert.deepEqual(litText(grid(15, 5), 'HOLA', 3), exact);
  const xs = exact.map((pos) => Number(pos.split(',')[0]));
  assert.equal(Math.min(...xs), 0);
  assert.equal(Math.max(...xs), 14);
  // 16x6: sobra 1 columna y 1 fila; floor deja el sobrante a la
  // derecha y abajo: origen (0,0), columna 15 y fila 5 apagadas.
  const parity = litText(grid(16, 6), 'HOLA', 0);
  assert.deepEqual(parity, exact, 'mismo origen (0,0) que en 15x5');
  // Alto 4: origen_y = floor((4-5)/2) = -1, se ven las filas 1..4.
  assert.deepEqual(litText(grid(11, 4), 'HI', 0),
    expectedFromRows(HI_ROWS.slice(1), 2, 0));
});

test('apps de ejemplo: reloj, temporizador, dado, semáforo, dibujo, Simon, metrónomo', () => {
  const apps = require('../coordinated-apps.js');
  function run(width, height, factory) {
    const runtime = createCoordinator({
      pixels: grid(width, height), font: FONT_3X5, sendLight: () => {}
    });
    const app = factory(runtime.tacmag);
    let now = 0;
    const advance = (ms, step = 25) => {
      for (let t = 0; t < ms; t += step) { now += step; runtime.tick(now); }
    };
    return { runtime, app, advance };
  }

  let r = run(7, 5, apps.reloj);
  r.runtime.touch('p-6-2'); // mitad derecha: +1 minuto
  assert.equal(r.app.state().minute, 1);
  assert.equal(r.app.state().showHours, false);

  r = run(7, 6, apps.temporizador);
  r.runtime.touch('p-0-5'); // +30 s
  assert.equal(r.app.state().remaining, 30);
  r.runtime.touch('p-6-0'); // arranca
  r.advance(1000, 100);
  assert.equal(r.app.state().remaining, 29);

  r = run(3, 3, apps.dado);
  r.runtime.touch('p-1-1');
  r.advance(900, 90);
  assert.ok(r.app.state().face >= 1 && r.app.state().face <= 6);
  assert.equal(r.app.state().rolling, 0);

  r = run(3, 3, apps.semaforo);
  assert.equal(r.app.state().state, 'green');
  r.advance(4100, 100);
  assert.equal(r.app.state().state, 'amber');

  r = run(3, 3, apps.semaforo);
  r.runtime.touch('p-2-2'); // peatón acorta el verde
  r.advance(600, 100);
  assert.equal(r.app.state().state, 'amber');

  r = run(3, 3, apps.dibujo);
  r.runtime.touch('p-0-0');
  assert.equal(r.app.state().painted, 1);
  for (let i = 0; i < 4; i += 1) r.runtime.touch('p-0-0');
  assert.equal(r.app.state().painted, 0); // ciclo completo hasta apagado
  // Deslizar sin soltar pinta con el pincel; toque largo borra.
  r.runtime.touch('p-0-0'); // cian, pincel cian, dedo puesto
  r.runtime.touch('p-1-0'); // desliza: pinta sin ciclar
  r.runtime.touch('p-2-0');
  assert.equal(r.app.state().painted, 3);
  r.runtime.release('p-0-0');
  r.runtime.release('p-1-0');
  // p-2-0 sigue pulsado con su señal de vida: toque largo.
  for (let i = 0; i < 7; i += 1) { r.runtime.refresh('p-2-0'); r.advance(100, 100); }
  assert.equal(r.app.state().painted, 0);
  r.runtime.release('p-2-0');

  r = run(2, 2, apps.simon);
  r.runtime.touch('p-0-0'); // empieza
  r.advance(800, 100); // destello + apagado -> input
  assert.equal(r.app.state().phase, 'input');
  const cells = ['p-0-0', 'p-1-0', 'p-0-1', 'p-1-1'];
  r.runtime.touch(cells[r.app.state().sequence[0] - 1]);
  r.runtime.release(cells[r.app.state().sequence[0] - 1]);
  assert.equal(r.app.state().length, 2);
  assert.equal(r.app.state().phase, 'playback');

  r = run(7, 5, apps.metronomo);
  r.advance(1100, 25);
  assert.ok(r.app.state().beat >= 1);
  r.runtime.touch('p-6-2');
  assert.equal(r.app.state().bpm, 65);
});

test('Simon: como el juguete, reposo en negro y luz solo al pulsar', () => {
  const apps = require('../coordinated-apps.js');
  const orders = new Map();
  const runtime = createCoordinator({
    pixels: grid(2, 2),
    sendLight: (id, order) => orders.set(id, order)
  });
  const app = apps.simon(runtime.tacmag);
  const lit = () => [...orders.entries()]
    .filter(([, order]) => order.type === 'light').map(([id]) => id);
  const off = () => [...orders.values()]
    .filter((order) => order.type === 'off').length;

  // Atracción: un cuadrante destella y los demás están apagados,
  // sin tenues; entre destello y destello, todo el panel en negro.
  assert.equal(app.state().phase, 'idle');
  assert.deepEqual(lit(), ['p-0-0']);
  assert.equal(off(), 3);
  runtime.tick(400);
  assert.deepEqual(lit(), [], 'negro entre destellos');
  assert.equal(off(), 4);
  runtime.tick(800);
  assert.deepEqual(lit(), ['p-1-0'], 'la atracción avanza sola');

  runtime.touch('p-0-0'); // empieza
  runtime.release('p-0-0');
  assert.equal(app.state().phase, 'playback');
  assert.equal(app.state().length, 1);
  runtime.tick(1200); // primer destello de la secuencia
  assert.equal(lit().length, 1);
  assert.equal(off(), 3);
  runtime.tick(1600); // se apaga: negro
  assert.deepEqual(lit(), []);
  runtime.tick(2000); // fin de playback -> input, sigue negro
  assert.equal(app.state().phase, 'input');
  assert.deepEqual(lit(), []);

  // Respuesta: encendido mientras se pulsa, apagado al soltar, y
  // la ronda siguiente no arranca hasta soltar.
  const cells = ['p-0-0', 'p-1-0', 'p-0-1', 'p-1-1'];
  const cell = cells[app.state().sequence[0] - 1];
  runtime.touch(cell);
  assert.deepEqual(lit(), [cell], 'pulsar enciende el cuadrante');
  runtime.tick(2600);
  assert.deepEqual(lit(), [cell], 'sigue encendido mientras se mantiene');
  assert.equal(app.state().phase, 'input');
  runtime.release(cell);
  assert.deepEqual(lit(), [], 'soltar apaga: todo negro');
  assert.equal(app.state().phase, 'playback');
  assert.equal(app.state().length, 2);
});

test('runtime coordinado: soltar con duración y toque largo', () => {
  const runtime = createCoordinator({ pixels: grid(3, 3) });
  const events = [];
  runtime.tacmag.on_touch((p) => events.push(`press ${p.x},${p.y}`));
  runtime.tacmag.on_release((p, ms) => events.push(`release ${p.x},${p.y} ${ms}`));
  runtime.tacmag.on_long_touch((p, ms) => events.push(`long ${p.x},${p.y} ${ms}`));

  runtime.tick(1000);
  runtime.touch('p-0-0');
  runtime.tick(1120);
  runtime.release('p-0-0');
  assert.deepEqual(events, ['press 0,0', 'release 0,0 120']);

  runtime.touch('p-2-2');
  runtime.tick(1320); runtime.refresh('p-2-2'); // señal de vida del dedo
  runtime.tick(1520); runtime.refresh('p-2-2');
  runtime.tick(1600); // 480 ms: aún no
  assert.equal(events.filter((e) => e.startsWith('long')).length, 0);
  runtime.tick(1720); runtime.refresh('p-2-2');
  runtime.tick(1800); // 680 ms sin soltar: toque largo, una vez
  runtime.tick(1920); runtime.refresh('p-2-2');
  runtime.tick(2600);
  assert.deepEqual(events.filter((e) => e.startsWith('long')), ['long 2,2 680']); // al confirmar el esclavo >=600
  runtime.release('p-2-2');
  assert.equal(events.at(-1), 'release 2,2 1480');
});

test('dibujo: deslizar soltando antes pinta; retirar pulsado no bloquea', () => {
  const apps = require('../coordinated-apps.js');
  const orders = new Map();
  const runtime = createCoordinator({
    pixels: grid(3, 3),
    sendLight: (id, order) => orders.set(id, order)
  });
  const app = apps.dibujo(runtime.tacmag);
  runtime.tick(1000);
  runtime.touch('p-0-0'); // cian
  runtime.tick(1150);
  runtime.release('p-0-0');
  runtime.tick(1600); // toque separado: cicla a rosa
  runtime.touch('p-0-0');
  runtime.tick(1750);
  runtime.release('p-0-0'); // suelta antes de pulsar el vecino
  runtime.tick(1780);
  runtime.touch('p-1-0'); // desliza: pinta rosa, no cicla a cian
  assert.equal(orders.get('p-1-0').color, '#f472b6');
  // Retirar p-1-0 pulsado: release sintetizado, pincel libre.
  runtime.setPixels(grid(3, 3).filter((px) => px.id !== 'p-1-0'));
  runtime.tick(3000);
  runtime.touch('p-2-0'); // toque nuevo: cicla a cian
  assert.equal(orders.get('p-2-0').color, '#22d3ee');
  assert.ok(app.state().painted >= 2);
});

test('toque largo sin señal de vida no dispara (retirar pulsado)', () => {
  const runtime = createCoordinator({ pixels: grid(3, 3) });
  const events = [];
  runtime.tacmag.on_long_touch((p, ms) => events.push(`long ${p.x},${p.y} ${ms}`));
  runtime.tick(1000);
  runtime.touch('p-1-1');
  // La pieza se retira con el dedo puesto: deja de repetir el
  // pulsado y el maestro aún no lo sabe por timeout. No debe
  // disparar el toque largo fantasma (borraba el dibujo).
  runtime.tick(2000);
  runtime.tick(5000);
  assert.deepEqual(events, []);
  // Si el refresco vuelve (dedo sigue ahí), dispara entonces.
  runtime.refresh('p-1-1');
  runtime.tick(5100);
  assert.equal(events.length, 1);
});


test('toque largo: retirar a los 401 ms no borra (confirmación esclavo)', () => {
  const runtime = createCoordinator({ pixels: grid(3, 3) });
  const events = [];
  runtime.tacmag.on_long_touch((p, ms) => events.push(ms));
  runtime.tick(0);
  runtime.touch('p-1-1');
  runtime.tick(200); runtime.refresh('p-1-1'); // confirma 200 ms
  runtime.tick(400); runtime.refresh('p-1-1'); // confirma 400 ms
  // Retirada a los 401 ms: el refresco de 400 ms sigue fresco a
  // los 600 ms, pero el esclavo nunca confirmó 600 ms.
  runtime.tick(600);
  runtime.tick(1000);
  assert.deepEqual(events, []);
  // Si el dedo sigue y el esclavo confirma 600 ms, dispara.
  runtime.refresh('p-1-1');
  runtime.tick(1100);
  assert.equal(events.length, 1);
});

test('Simon: forma sin cuatro cuadrantes no empieza; reinicio espera al rojo', () => {
  const apps = require('../coordinated-apps.js');
  // Forma en L: 3 arriba + 1; falta el cuadrante inferior derecho.
  const lshape = [
    { id: 'a', x: 0, y: 0 }, { id: 'b', x: 1, y: 0 },
    { id: 'c', x: 2, y: 0 }, { id: 'd', x: 0, y: 1 }
  ];
  let runtime = createCoordinator({ pixels: lshape });
  let app = apps.simon(runtime.tacmag);
  assert.equal(app.state().valid, false);
  runtime.touch('a'); runtime.release('a');
  assert.equal(app.state().phase, 'idle');
  assert.equal(app.state().length, 0);

  // Reiniciar durante el rojo de fallo no oculta la primera jugada.
  const orders = new Map();
  runtime = createCoordinator({
    pixels: grid(2, 2),
    sendLight: (id, order) => orders.set(id, order)
  });
  app = apps.simon(runtime.tacmag);
  let now = 0;
  const advance = (ms) => {
    for (let t = 0; t < ms; t += 100) { now += 100; runtime.tick(now); }
  };
  runtime.touch('p-0-0'); runtime.release('p-0-0');
  advance(1200); // destello + negro -> input
  assert.equal(app.state().phase, 'input');
  const cells = ['p-0-0', 'p-1-0', 'p-0-1', 'p-1-1'];
  const wrong = cells[app.state().sequence[0] % 4];
  runtime.touch(wrong); runtime.release(wrong); // fallo: rojo 600 ms
  assert.equal(app.state().phase, 'over');
  runtime.touch('p-0-0'); runtime.release('p-0-0'); // demasiado pronto
  assert.equal(app.state().phase, 'over', 'no reinicia durante el rojo');
  advance(700); // termina el rojo
  runtime.touch('p-0-0'); runtime.release('p-0-0');
  assert.equal(app.state().phase, 'playback');
  assert.equal(app.state().length, 1);
  advance(400); // primer destello visible, no tapado por rojo
  const lit = [...orders.values()].filter((o) => o.type === 'light');
  assert.equal(lit.length, 1);
});

test('Mezclador 3x3: gestos RGB y luminosidad en ambos sentidos', () => {
  const apps = require('../coordinated-apps.js');
  const orders = new Map();
  const runtime = createCoordinator({
    pixels: grid(3, 3),
    sendLight: (id, order) => orders.set(id, order)
  });
  const app = apps.mezclador(runtime.tacmag);
  assert.deepEqual(app.state(), { r: 96, g: 96, b: 96, lum: 0.6 });
  // Panel con el color actual y centro marcado distinto.
  assert.equal(orders.get('p-0-0').color, '#3a3a3a');
  assert.notEqual(orders.get('p-1-1').color, orders.get('p-0-0').color);
  const drag = (from, to) => {
    runtime.touch(`p-${from[0]}-${from[1]}`);
    runtime.touch(`p-${to[0]}-${to[1]}`);
    runtime.release(`p-${from[0]}-${from[1]}`);
    runtime.release(`p-${to[0]}-${to[1]}`);
    runtime.tick(runtime.tacmag.now_ms() + 1000);
  };
  drag([1,1],[0,1]); assert.equal(app.state().r, 128); // +rojo
  drag([0,1],[1,1]); assert.equal(app.state().r, 96);  // -rojo
  drag([1,1],[2,1]); assert.equal(app.state().b, 128); // +azul
  drag([2,1],[1,1]); assert.equal(app.state().b, 96);  // -azul
  drag([1,1],[1,0]); assert.equal(app.state().g, 128); // +verde
  drag([1,0],[1,1]); assert.equal(app.state().g, 96);  // -verde
  drag([1,1],[1,2]); assert.ok(Math.abs(app.state().lum - 0.5) < 1e-9);
  drag([1,2],[1,1]); assert.ok(Math.abs(app.state().lum - 0.6) < 1e-9);
});

test('Ambiente: fundido lento, toque cambia paleta, largo pausa', () => {
  const apps = require('../coordinated-apps.js');
  const orders = new Map();
  const runtime = createCoordinator({
    pixels: grid(3, 3),
    sendLight: (id, order) => orders.set(id, order)
  });
  const app = apps.ambiente(runtime.tacmag);
  const advance = (ms) => runtime.tick(runtime.tacmag.now_ms() + ms);
  assert.equal(app.state().palette, 'atardecer');
  const first = orders.get('p-0-0').color;
  advance(250);
  const nudged = orders.get('p-0-0').color;
  // Muy lento: en 250 ms el color apenas se mueve (o nada, por redondeo).
  const chan = (hex, i) => parseInt(hex.slice(1 + i * 2, 3 + i * 2), 16);
  for (let i = 0; i < 3; i += 1) {
    assert.ok(Math.abs(chan(nudged, i) - chan(first, i)) <= 2);
  }
  advance(24000); // una transición completa: otro color de la paleta
  assert.notEqual(orders.get('p-0-0').color, first);
  // Toque corto: siguiente paleta.
  runtime.touch('p-0-0'); advance(100); runtime.release('p-0-0');
  assert.equal(app.state().palette, 'oceano');
  // Toque largo: pausa y el color se congela; soltar no cambia paleta.
  runtime.touch('p-0-0');
  for (let i = 0; i < 8; i += 1) { runtime.refresh('p-0-0'); advance(100); }
  assert.equal(app.state().paused, true);
  runtime.release('p-0-0');
  assert.equal(app.state().palette, 'oceano');
  const frozen = orders.get('p-0-0').color;
  advance(10000);
  assert.equal(orders.get('p-0-0').color, frozen);
});

test('Presencia: apagado, paso enciende, inactividad apaga; sin módulo degrada', () => {
  const apps = require('../coordinated-apps.js');
  const orders = new Map();
  const runtime = createCoordinator({
    pixels: grid(3, 3),
    modules: [{ id: 'pres', type: 'presencia' }],
    sendLight: (id, order) => orders.set(id, order)
  });
  const app = apps.presencia(runtime.tacmag);
  const advance = (ms) => runtime.tick(runtime.tacmag.now_ms() + ms);
  assert.equal(app.state().hasPresence, true);
  assert.equal(app.state().on, false);
  assert.equal(orders.get('p-0-0').type, 'off');
  assert.equal(runtime.motion(0.8), true);
  assert.equal(app.state().on, true);
  assert.equal(orders.get('p-0-0').type, 'light');
  advance(26000); // fundiendo, aún encendido
  assert.equal(app.state().on, true);
  assert.ok(app.state().level < 0.65);
  advance(5000); // 31 s sin paso: apagado
  assert.equal(app.state().on, false);
  assert.equal(orders.get('p-0-0').type, 'off');
  // Quitar el módulo: degrada a ambiente tenue, no finge detectar.
  runtime.setModules([]);
  assert.equal(app.state().hasPresence, false);
  assert.equal(app.state().on, true);
  assert.equal(runtime.motion(1), false);
});

test('Invaders 3x4: botones, disparo, explosión, fin y reinicio', () => {
  const apps = require('../coordinated-apps.js');
  const orders = new Map();
  const runtime = createCoordinator({
    pixels: grid(3, 4),
    sendLight: (id, order) => orders.set(id, order)
  });
  const app = apps.invaders(runtime.tacmag);
  const advance = (ms) => {
    for (let t = 0; t < ms; t += 100) runtime.tick(runtime.tacmag.now_ms() + 100);
  };
  assert.equal(app.state().ship, 1);
  assert.deepEqual(app.state().invaders, [{ x: 1, y: 0 }]);
  runtime.touch('p-0-3'); runtime.release('p-0-3');
  assert.equal(app.state().ship, 0); // botón izquierdo
  runtime.touch('p-2-3'); runtime.release('p-2-3');
  assert.equal(app.state().ship, 1); // botón derecho
  runtime.touch('p-1-3'); runtime.release('p-1-3'); // disparo
  assert.deepEqual(app.state().bullet, { x: 1, y: 2 });
  advance(400); // el disparo sube y alcanza al invader
  assert.equal(app.state().score, 1);
  assert.equal(app.state().booms, 1);
  assert.equal(orders.get('p-1-0').color, '#ffffff'); // explosión intensa
  advance(400);
  assert.equal(app.state().booms, 0); // y desaparece
  // Sin disparar, un invader acaba llegando abajo: fin en rojo.
  for (let i = 0; i < 80 && app.state().phase === 'play'; i += 1) advance(500);
  assert.equal(app.state().phase, 'over');
  assert.equal(orders.get('p-0-0').color, '#ef4444');
  runtime.touch('p-1-3'); runtime.release('p-1-3'); // demasiado pronto
  assert.equal(app.state().phase, 'over');
  advance(700);
  runtime.touch('p-1-3'); runtime.release('p-1-3');
  assert.equal(app.state().phase, 'play');
  assert.equal(app.state().score, 0);
  assert.deepEqual(app.state().invaders, [{ x: 1, y: 0 }]);
});
