'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { createCoordinator } = require('../coordinator.js');
const { tresEnRaya, intelliLamp } = require('../coordinated-apps.js');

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
