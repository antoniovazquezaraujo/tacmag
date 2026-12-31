'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { Mesh } = require('../model.js');

function advance(mesh, ms) {
  let remaining = ms;
  while (remaining > 0) {
    const step = Math.min(50, remaining);
    mesh.tick(step);
    remaining -= step;
  }
}

function lights(mesh) {
  return mesh.snapshot()
    .sort((a, b) => a.position.x - b.position.x || a.position.y - b.position.y)
    .map((n) => n.light.on);
}

test('los píxeles descubren vecinos y coordenadas solo por mensajes', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'maestro', 'A');
  mesh.addPixel(1, 0, 'esclavo', 'B');
  mesh.addPixel(2, 0, 'esclavo', 'C');
  advance(mesh, 600);
  const nodes = mesh.snapshot().sort((a, b) => a.position.x - b.position.x);
  assert.deepEqual(nodes.map((n) => n.coord.x), [0, 1, 2]);
  assert.deepEqual(nodes[1].neighbors.sort(), ['este', 'oeste']);
  assert.equal(nodes[2].knownCount, 3);
});

test('intermitente: tocar propaga el estado y sigue al pasar de tres a dos', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'maestro', 'A');
  mesh.addPixel(1, 0, 'esclavo', 'B');
  mesh.addPixel(2, 0, 'esclavo', 'C');
  mesh.loadApp('intermitente');
  advance(mesh, 700);

  const patterns = new Set();
  for (let i = 0; i < 20; i += 1) {
    advance(mesh, 100);
    patterns.add(lights(mesh).map(Number).join(''));
  }
  assert.ok(patterns.has('101'), `patrones vistos: ${[...patterns]}`);
  assert.ok(patterns.has('010'), `patrones vistos: ${[...patterns]}`);

  // Retirar el central durante la ejecución: el maestro sigue parpadeando,
  // pero el esclavo separado se queda sin alimentación y se apaga.
  mesh.removePixel(1, 0);
  advance(mesh, 300);
  assert.equal(mesh.nodes.size, 2);
  const after = new Set();
  for (let i = 0; i < 20; i += 1) {
    advance(mesh, 100);
    after.add(lights(mesh).map(Number).join(''));
  }
  assert.ok(after.has('10'), `tras retirar: ${[...after]}`);
  assert.ok(after.has('00'), `tras retirar: ${[...after]}`);
  assert.deepEqual(mesh.snapshot().sort((a, b) => a.position.x - b.position.x).map((n) => n.powered), [true, false]);
  for (const node of mesh.snapshot()) {
    assert.equal(node.app.id, 'intermitente');
    assert.equal(node.shared.activo.value, true);
  }
});

test('intermitente con dos vecinos: se alternan y el toque llega al otro', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'maestro', 'A');
  mesh.addPixel(1, 0, 'esclavo', 'B');
  mesh.addPixel(2, 0, 'esclavo', 'C');
  mesh.loadApp('intermitente');
  advance(mesh, 700);
  mesh.removePixel(2, 0);
  advance(mesh, 300);
  const patterns = new Set();
  for (let i = 0; i < 20; i += 1) {
    advance(mesh, 100);
    patterns.add(lights(mesh).map(Number).join(''));
  }
  assert.ok(patterns.has('10') && patterns.has('01'), `patrones: ${[...patterns]}`);

  mesh.touchAt(0, 0); // apagar tocando un extremo
  advance(mesh, 600);
  for (const node of mesh.snapshot()) assert.equal(node.shared.activo.value, false);
  assert.deepEqual(lights(mesh), [false, false]);
});

test('onda táctil: se propaga de vecino en vecino con retardo', () => {
  const mesh = new Mesh({ benchPower: true });
  for (let x = 0; x < 5; x += 1) mesh.addPixel(x, 0, x === 0 ? 'maestro' : 'esclavo', `P${x}`);
  mesh.loadApp('onda');
  advance(mesh, 900);
  mesh.touchAt(0, 0);
  advance(mesh, 60);
  assert.equal(lights(mesh)[0], true);
  assert.equal(lights(mesh)[4], false, 'el extremo lejano aún no debe encenderse');
  let farLit = false;
  for (let i = 0; i < 30 && !farLit; i += 1) {
    advance(mesh, 50);
    farLit = lights(mesh)[4];
  }
  assert.equal(farLit, true, 'la onda debe llegar al extremo propagándose');
});

test('letras: cada nodo calcula su parte y el patrón se desplaza', () => {
  const mesh = new Mesh({ benchPower: true });
  for (let y = 0; y < 5; y += 1) {
    for (let x = 0; x < 16; x += 1) {
      mesh.addPixel(x, y, x === 0 && y === 0 ? 'maestro' : 'esclavo');
    }
  }
  mesh.loadApp('letras', 'HOLA');
  advance(mesh, 2500);
  const frame1 = lights(mesh).map(Number).join('');
  assert.ok(frame1.includes('1'), 'debe haber píxeles encendidos formando letras');
  advance(mesh, 500);
  const frame2 = lights(mesh).map(Number).join('');
  assert.notEqual(frame1, frame2, 'el texto debe desplazarse con el tiempo');
  const someNode = mesh.snapshot().find((n) => n.position.x === 15 && n.position.y === 4);
  assert.equal(someNode.app.id, 'letras', 'la aplicación llega hasta el nodo más lejano');
  assert.ok(someNode.bounds && someNode.bounds.width >= 10,
    `anchura aprendida por gossip: ${someNode.bounds && someNode.bounds.width}`);
});

test('añadir un píxel en caliente: aprende aplicación y coordenadas', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'maestro', 'A');
  mesh.addPixel(1, 0, 'esclavo', 'B');
  mesh.loadApp('intermitente');
  advance(mesh, 700);
  const added = mesh.addPixel(2, 0, 'esclavo', 'C');
  advance(mesh, 900);
  assert.equal(added.app.id, 'intermitente');
  assert.equal(added.coord.x, 2);
});


test('sin maestro ni USB: los esclavos no se encienden ni responden', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'esclavo', 'A');
  mesh.addPixel(1, 0, 'esclavo', 'B');
  mesh.addPixel(2, 0, 'esclavo', 'C');
  assert.equal(mesh.loadApp('intermitente'), 0, 'la aplicación no puede entrar sin maestro/USB');
  advance(mesh, 1000);
  assert.deepEqual(lights(mesh), [false, false, false]);
  assert.deepEqual(mesh.snapshot().map((n) => n.powered), [false, false, false]);
  assert.equal(mesh.messagesSent, 0, 'sin energía tampoco hay mensajes');

  mesh.touchAt(1, 0);
  advance(mesh, 500);
  assert.deepEqual(lights(mesh), [false, false, false]);
  assert.equal(mesh.snapshot()[1].shared.activo.value, true, 'el toque no cambia el estado');

  // Al conectar un maestro con alimentación de laboratorio, la componente recibe energía y puede funcionar.
  mesh.addPixel(3, 0, 'maestro', 'M');
  assert.equal(mesh.loadApp('intermitente'), 1);
  advance(mesh, 1000);
  assert.deepEqual(mesh.snapshot().sort((a, b) => a.position.x - b.position.x).map((n) => n.powered),
    [true, true, true, true]);
  const patterns = new Set();
  for (let i = 0; i < 20; i += 1) {
    advance(mesh, 100);
    patterns.add(lights(mesh).map(Number).join(''));
  }
  assert.ok([...patterns].some((pattern) => pattern.includes('1')), `patrones: ${[...patterns]}`);
});

test('tres en raya: turnos, victoria y reinicio por gossip', () => {
  const mesh = new Mesh({ benchPower: true });
  for (let y = 0; y < 3; y += 1) {
    for (let x = 0; x < 3; x += 1) {
      mesh.addPixel(x, y, x === 1 && y === 1 ? 'maestro' : 'esclavo');
    }
  }
  mesh.loadApp('tres-en-raya');
  advance(mesh, 1000);

  mesh.touchAt(0, 0); // X
  advance(mesh, 500);
  mesh.touchAt(0, 0); // ocupada: no consume turno
  advance(mesh, 300);
  assert.equal(mesh.snapshot()[0].shared.partida.value.turno, 'O');

  mesh.touchAt(0, 1); // O
  advance(mesh, 500);
  mesh.touchAt(1, 0); // X
  advance(mesh, 500);
  mesh.touchAt(1, 1); // O
  advance(mesh, 500);
  mesh.touchAt(2, 0); // X gana la fila superior
  advance(mesh, 800);

  for (const node of mesh.snapshot()) {
    assert.equal(node.app.id, 'tres-en-raya');
    assert.equal(node.shared.partida.value.ganador, 'X');
    assert.deepEqual(node.shared.partida.value.lineaGanadora, [0, 1, 2]);
  }

  mesh.touchAt(2, 2); // tocar tras el final reinicia
  advance(mesh, 800);
  for (const node of mesh.snapshot()) {
    assert.deepEqual(node.shared.partida.value.tablero, Array(9).fill(''));
    assert.equal(node.shared.partida.value.turno, 'X');
  }
});

test('un solo píxel maestro funciona como interruptor y señalizador', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'maestro');
  mesh.loadApp('un-pixel');
  advance(mesh, 200);
  assert.equal(mesh.snapshot()[0].light.on, false);

  mesh.touchAt(0, 0); // luz fija
  advance(mesh, 100);
  assert.equal(mesh.snapshot()[0].light.on, true);
  assert.equal(mesh.snapshot()[0].light.color, '#fbbf24');

  mesh.touchAt(0, 0); // respiración
  advance(mesh, 600);
  assert.equal(mesh.snapshot()[0].light.color, '#22d3ee');
  assert.ok(mesh.snapshot()[0].light.brightness > 0.15);

  mesh.touchAt(0, 0); // SOS: empieza con un punto encendido
  advance(mesh, 50);
  assert.equal(mesh.snapshot()[0].light.on, true);
  assert.equal(mesh.snapshot()[0].light.color, '#f59e0b');

  mesh.touchAt(0, 0); // semáforo: empieza en rojo
  advance(mesh, 50);
  assert.equal(mesh.snapshot()[0].light.color, '#ef4444');

  mesh.touchAt(0, 0); // apagado
  advance(mesh, 50);
  assert.equal(mesh.snapshot()[0].light.on, false);
});

test('módulos externos: batería alimenta sin ocupar celda; sonido/radio no son pantalla', () => {
  const mesh = new Mesh({ benchPower: true });
  mesh.addPixel(0, 0, 'maestro', 'M');
  mesh.addPixel(1, 0, 'esclavo', 'A');
  mesh.addPixel(2, 0, 'bateria', 'BAT');
  mesh.addPixel(0, 1, 'sonido', 'SND');
  mesh.addPixel(1, 1, 'radio', 'RAD');
  advance(mesh, 800);
  assert.deepEqual(mesh.screenPixels().map((p) => p.id).sort(), ['A', 'M']);
  assert.deepEqual(mesh.modules().map((m) => m.type).sort(),
    ['bateria', 'radio', 'sonido']);
  const master = mesh.snapshot().find((n) => n.id === 'M');
  assert.equal(master.bounds.count, 2, 'la forma solo cuenta píxeles');
  assert.equal(mesh.touchAt(2, 0).light.on, false, 'la batería no es celda táctil');

  // Sin maestro, la batería mantiene alimentado el fragmento;
  // sin batería ni USB, el esclavo se apaga del todo.
  mesh.removePixel(0, 0);
  advance(mesh, 300);
  assert.equal(mesh.snapshot().find((n) => n.id === 'A').powered, true);
  mesh.removePixel(2, 0);
  advance(mesh, 300);
  const slave = mesh.snapshot().find((n) => n.id === 'A');
  assert.equal(slave.powered, false);
  assert.equal(slave.light.on, false);
});

test('USB alimenta sin ser píxel ni coordinador, incluso al retirar otra fuente', () => {
  const mesh = new Mesh();
  const master = mesh.addPixel(0, 0, 'maestro');
  assert.equal(master.powered, false);
  mesh.addPixel(1, 0, 'esclavo');
  mesh.addPixel(2, 0, 'usb');
  mesh.addPixel(0, 1, 'usb');
  assert.equal(mesh.loadApp('onda'), 1);
  assert.equal(mesh.screenPixels().length, 2);
  assert.equal(mesh.modules().length, 2);
  mesh.removePixel(0, 1);
  assert.equal(master.powered, true);
  mesh.removePixel(0, 0);
  assert.equal(mesh.loadApp('onda'), 0);
  assert.equal(mesh.screenPixels().length, 1);
  mesh.removePixel(2, 0);
  assert.equal(mesh.screenPixels().length, 0);
});
