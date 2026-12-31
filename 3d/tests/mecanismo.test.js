'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const html = fs.readFileSync(path.join(__dirname, '..', 'mecanismo.html'), 'utf8');
const script = new vm.Script(html.match(/<script>([\s\S]*?)<\/script>/)[1]);

// Ejecuta los controles y los cálculos del HTML sin un navegador.
// El contexto gráfico comprueba los datos enviados, sin rasterizar.
function viewer() {
  const elements = new Map();
  const gl = new Proxy({
    getProgramParameter: () => true,
    getShaderParameter: () => true,
    bufferData(target, vertices) {
      assert.ok(vertices.length > 0 && vertices.length % 18 === 0);
      assert.ok(vertices.every(Number.isFinite));
    },
    drawArrays(mode, start, count) {
      assert.ok(count > 0 && count % 3 === 0);
    }
  }, { get: (target, key) => target[key] ?? (() => {}) });

  function element() {
    return {
      clientWidth: 960, clientHeight: 720, style: {}, children: [],
      getContext: () => gl,
      setAttribute(key, value) { this[key] = value; },
      append(child) { this.children.push(child); },
      replaceChildren() { this.children = []; }
    };
  }
  function find(selector) {
    if (!elements.has(selector)) elements.set(selector, element());
    return elements.get(selector);
  }
  const context = vm.createContext({
    document: {
      createElement: element,
      querySelector: find,
      querySelectorAll: selector => find(selector.split(' ')[0]).children
    },
    atob, URLSearchParams, location: { search: '' }, devicePixelRatio: 1,
    ResizeObserver: class { observe() {} }
  });
  script.runInContext(context);
  const step = name => find('.steps').children.find(b => b.textContent === name).onclick();
  return { find, step, read: code => vm.runInContext(code, context) };
}

test('extracción y acople muestran la compresión y el estado del contacto', () => {
  const { find, step } = viewer();
  step('Asentada');
  assert.equal(find('.tag').textContent, 'En contacto');
  assert.match(find('#cut').innerHTML, /0,35 mm/);
  step('0,50 mm');
  assert.equal(find('output').textContent, '0,50 mm');
  assert.equal(find('.tag').textContent, 'Abierto');
  assert.match(find('#cut').innerHTML, /0,45 mm/);
  find('nav').children[1].onclick();
  step('Primer contacto');
  assert.match(find('#cut').innerHTML, /0,00 mm/);
  step('Unidos');
  assert.match(find('#cut').innerHTML, /0,35 mm/);
});

test('en las cinco escenas solo la perspectiva amplía el borde cercano', () => {
  const { find, read } = viewer();
  assert.equal(find('nav').children.length, 5);
  // Dos bordes de 20 mm paralelos a la pantalla a distintas profundidades.
  const width = read(`depth => {
    const [left, right] = [-10, 10].map(x =>
      project(...R.map((r, i) => x * r + depth * V[i] + (i === 2 ? focus : 0))));
    return right[0] - left[0];
  }`);
  for (const button of find('nav').children) {
    button.onclick();
    find('#persp').onclick();
    assert.ok(width(20) > width(-20));
    find('#ortho').onclick();
    assert.ok(Math.abs(width(20) - width(-20)) < 1e-6);
    for (const step of find('.steps').children) {
      step.onclick();
      assert.doesNotMatch(find('output').textContent, /NaN|Infinity/);
    }
  }
});

test('las mallas, las cotas del corte y las alturas de los imanes coinciden', () => {
  const { find, read, step } = viewer();
  const levels = read(`name => {
    const bytes = Uint8Array.from(atob(data[name]), x => x.charCodeAt(0));
    const coords = new DataView(bytes.buffer);
    const z = new Set();
    for (let i = 4; i < bytes.length; i += 6) z.add(coords.getInt16(i, true) / 1000);
    return [...z].sort((a, b) => a - b);
  }`);
  assert.deepEqual([...levels('top')], [7, 7.4, 8]);
  assert.deepEqual([...levels('mag')], [.75, 3.75]);
  assert.deepEqual([...levels('steel')], [.65, 3.85]);
  assert.equal(read('highZ - lowZ'), 3.5);
  assert.equal(read('highZ + lowZ'), read('height'));
  assert.equal(read('height - remaining - highZ - 1.5').toFixed(2), '0.15');
  find('nav').children[2].onclick();
  for (const mm of ['0,40', '0,60', '0,15']) assert.ok(find('#cut').innerHTML.includes(mm));
  find('nav').children[3].onclick();
  for (const pos of ['Posición real', 'Separar 8 mm']) {
    step(pos);
    for (const mm of ['5,75', '4,00', '2,25']) assert.ok(find('#cut').innerHTML.includes(mm));
    assert.match(find('#overlay').innerHTML, /Imán · 2,25 mm/);
    assert.match(find('#overlay').innerHTML, /Acero · 5,75 mm/);
  }
  find('nav').children[0].onclick();
  assert.doesNotMatch(find('#cut').innerHTML, /Norte/);
});

test('el maestro lleva marca de orientación y el esclavo conserva el marco liso', () => {
  const { read } = viewer();
  assert.equal(read("'dot' in data"), false);
  const floor = read(`name => {
    const bytes = Uint8Array.from(atob(data[name]), x => x.charCodeAt(0));
    const coords = new DataView(bytes.buffer);
    const points = [];
    for (let i = 0; i < bytes.length; i += 6)
      if (coords.getInt16(i + 4, true) === 7850)
        points.push([coords.getInt16(i, true), coords.getInt16(i + 2, true)]);
    return points;
  }`);
  assert.equal(floor('body').length, 0);
  const mark = floor('masterBody');
  for (const [axis, min, max] of [[0, -9000, -6600], [1, 6600, 9000]]) {
    const values = mark.map(point => point[axis]);
    assert.deepEqual([Math.min(...values), Math.max(...values)], [min, max]);
  }
});

test('USB-C reversible en los cuatro bordes y en el perímetro 3×3', () => {
  const { find, read } = viewer();
  read(`const frames = [], renderPart = part;
    part = (name, x, y, ...args) => {
      if (name === 'masterBody' || name === 'body') frames.push([name, x, y]);
      renderPart(name, x, y, ...args);
    };`);
  find('nav').children[4].onclick();
  assert.equal(find('#edges').children.length, 4);
  for (const full of [true, false]) {
    find('#usbGrid').checked = full;
    find('#usbGrid').onchange();
    find('#edges').children.forEach((button, side) => {
      read('frames.length = 0');
      button.onclick();
      assert.equal(read("frames.filter(([name]) => name === 'masterBody').length"), 1);
      assert.equal(read("frames.some(([name,x,y]) => name === 'masterBody' && !x && !y)"), true);
      assert.equal(read("frames.filter(([name]) => name === 'body').length"), full ? 8 : 0);
      assert.equal(read('usbSide'), side);
      assert.match(find('#orientation').textContent, side === 0 ? /abajo.*este/ : /arriba.*sur/);
      find('#usbOpen').checked = !find('#usbOpen').checked;
      find('#usbOpen').onchange();
      assert.ok(read('data.usb_plug.length') > 0);
    });
  }
});
