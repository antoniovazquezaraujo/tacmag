'use strict';
/* Tutorial visual: ejecuta el Lua real de la plantilla de dibujo
 * con el Fengari incrustado en tutorial/index.html. Regresión:
 * arrastrar 4 celdas con pincel ámbar debe pintar 4 ámbar; la
 * plantilla antigua (booleano deslizando) cambiaba de color a
 * mitad porque el soltar del píxel anterior lo ponía a false. */
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

function loadTutorial() {
  const html = fs.readFileSync(
    path.join(__dirname, '..', '..', 'tutorial', 'index.html'), 'utf8');
  const scripts = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)]
    .map((m) => m[1]);
  assert.equal(scripts.length, 2); // Fengari + tutorial
  const tmp = fs.mkdtempSync(path.join(require('node:os').tmpdir(), 'tacmag-tut-'));
  fs.writeFileSync(path.join(tmp, 'fengari.js'), scripts[0]);
  fs.writeFileSync(path.join(tmp, 'tutorial.js'), scripts[1]);
  global.window = globalThis; // el UMD de Fengari lo nombra al cargar
  const fengari = require(path.join(tmp, 'fengari.js'));
  const tutorial = require(path.join(tmp, 'tutorial.js'));
  return { fengari, tutorial };
}

test('tutorial: plantilla dibujo arrastra 4 celdas sin cambiar de color', () => {
  const { fengari, tutorial } = loadTutorial();
  const pixels = [0, 1, 2, 3].map((i) => ({ id: i + 1, x: i, y: 0, type: 'esclavo' }));
  const orders = new Map();
  let now = 0;
  const coord = tutorial.createCoordinator({
    pixels, nowMs: 0,
    sendLight: (id, order) => orders.set(id, order),
    log: () => {},
  });
  const rt = tutorial.createLuaRuntime(coord, fengari,
    (e) => { throw new Error(e); });
  assert.ok(rt.run(tutorial.PLAYGROUND_TEMPLATES.dibujo));
  const tap = (id) => {
    coord.tick(now += 50); coord.touch(id);
    coord.tick(now += 50); coord.release(id);
    coord.tick(now += 300);
  };
  tap(1); tap(1); // cicla rojo -> ámbar: pincel ámbar
  assert.equal(orders.get(1).color, '#f59e0b');
  orders.clear();
  // Arrastre real: pulsar el siguiente antes de soltar el anterior.
  coord.touch(1); coord.tick(now += 50);
  coord.touch(2); coord.release(1); coord.tick(now += 50);
  coord.touch(3); coord.release(2); coord.tick(now += 50);
  coord.touch(4); coord.release(3); coord.tick(now += 50);
  coord.release(4);
  assert.deepEqual([1, 2, 3, 4].map((id) => orders.get(id).color),
    ['#f59e0b', '#f59e0b', '#f59e0b', '#f59e0b']);
  // Y soltando antes de pulsar el vecino (sensor real) también.
  orders.clear();
  coord.tick(now += 300);
  coord.touch(1); coord.tick(now += 50); coord.release(1);
  coord.tick(now += 30); coord.touch(2);
  coord.tick(now += 50); coord.release(2);
  coord.tick(now += 30); coord.touch(3);
  coord.tick(now += 50); coord.release(3);
  assert.deepEqual([1, 2, 3].map((id) => orders.get(id).color),
    ['#f59e0b', '#f59e0b', '#f59e0b']);
  rt.close();
});
