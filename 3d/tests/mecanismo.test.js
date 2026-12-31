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

test('en las cuatro escenas solo la perspectiva amplía el borde cercano', () => {
  const { find, read } = viewer();
  assert.equal(find('nav').children.length, 4);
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
