'use strict';

const test = require('node:test');
const assert = require('node:assert/strict');
const { SinglePixel, Gestures, APPS, EXPRESSIONS, DOUBLE_MS, POWER_MS, countSegments, pattern } = require('../un-pixel/model.js');

function rig(options = {}) {
  const d = new SinglePixel(options);
  let t = 0;
  const wait = ms => { t += ms; d.tick(t); };
  const press = ms => { d.down(t); t += ms; d.up(t); };
  const click = () => { press(55); wait(DOUBLE_MS); };
  const double = () => { press(55); wait(65); press(55); wait(DOUBLE_MS); };
  const power = () => { press(POWER_MS + 50); wait(50); };
  return { d, wait, press, click, double, power, now: () => t };
}

test('reconocedor emite clic o doble, nunca ambos, y filtra pulsos cortos', () => {
  const events = [];
  const g = new Gestures((type, at) => events.push([type, at]));
  g.down(0); g.up(15); g.tick(300);
  assert.deepEqual(events, []);
  g.down(400); g.up(450); g.tick(679);
  assert.deepEqual(events, []);
  g.tick(680);
  assert.deepEqual(events, [['click', 400]]);
  g.down(1000); g.up(1055); g.down(1120); g.up(1175); g.tick(1500);
  assert.deepEqual(events, [['click', 400], ['double', 1000]]);
  g.down(1800); g.up(1850); g.down(1950); g.tick(1950 + POWER_MS);
  g.up(2000 + POWER_MS); g.tick(4000);
  assert.deepEqual(events, [['click', 400], ['double', 1000], ['power', 1950 + POWER_MS]]);
});

test('sin autoarranque, avance cíclico y persistencia únicamente al confirmar', () => {
  let saved = [];
  const r = rig({ lastApp: 'reflejos', saveLast: id => saved.push(id) });
  r.wait(20000);
  assert.equal(r.d.mode, 'menu');
  assert.equal(r.d.snapshot().selected.id, 'reflejos');
  r.click(); assert.equal(r.d.snapshot().selected.id, 'expresiones');
  r.click(); assert.equal(r.d.snapshot().selected.id, 'temporizador');
  assert.deepEqual(saved, []);
  r.double(); assert.equal(r.d.app, 'temporizador');
  assert.deepEqual(saved, ['temporizador']);
  r.power(); assert.equal(r.d.mode, 'off');
  r.click(); r.double(); assert.equal(r.d.mode, 'off');
  r.power(); assert.equal(r.d.mode, 'menu');
  assert.equal(r.d.snapshot().selected.id, 'temporizador');
  r.click(); r.power(); r.power();
  assert.equal(r.d.snapshot().selected.id, 'temporizador');
  assert.equal(r.d.state, null);
  assert.equal(new SinglePixel({ lastApp: 'borrada' }).snapshot().selected.id, APPS[0].id);
});

test('la pulsación larga durante una app no emite clic, ni al soltar ni al encender', () => {
  const r = rig({ lastApp: 'lampara' });
  r.double(); r.click(); assert.equal(r.d.state.on, true);
  let t = r.now(); r.d.down(t); r.d.tick(t + POWER_MS);
  assert.equal(r.d.mode, 'off');
  r.d.tick(t + POWER_MS + 300); r.d.up(t + POWER_MS + 500);
  assert.equal(r.d.mode, 'off');
  r.d.down(t + POWER_MS + 600); r.d.up(t + POWER_MS * 2 + 650);
  assert.equal(r.d.mode, 'menu'); assert.equal(r.d.snapshot().selected.id, 'lampara');
});

test('cancelación y rebote no activan ni cambian aplicación', () => {
  const r = rig();
  r.d.down(0); r.d.cancel(); r.d.tick(5000);
  assert.equal(r.d.snapshot().selected.id, 'temporizador');
  r.d.down(5100); r.d.up(5115); r.d.tick(5500);
  assert.equal(r.d.snapshot().selected.id, 'temporizador');
  r.d.down(5600); r.d.up(5650); r.d.cancel(); r.d.tick(9000);
  assert.equal(r.d.mode, 'menu'); assert.equal(r.d.snapshot().selected.id, 'temporizador');
});

test('temporizador cuenta minutos, alcanza alarma, silencia y cancela', () => {
  const r = rig(); r.double(); r.click(); r.click();
  assert.equal(r.d.state.minutes, 3);
  r.double(); assert.equal(r.d.state.phase, 'running');
  const end = r.d.state.ends;
  r.click(); assert.equal(r.d.state.ends, end + 60000);
  r.wait(r.d.state.ends - r.now() - 1); assert.equal(r.d.state.phase, 'running');
  r.wait(1); assert.equal(r.d.state.phase, 'alarm'); assert.equal(r.d.light(), '#ef4444');
  r.click(); assert.equal(r.d.state.phase, 'edit');
  r.double(); r.double(); assert.equal(r.d.state.phase, 'edit');
});

test('lámpara cambia color sin emitir además un clic', () => {
  const r = rig({ lastApp: 'lampara' }); r.double();
  assert.equal(r.d.state.on, false); r.click(); assert.equal(r.d.state.on, true);
  r.double(); assert.equal(r.d.state.on, true); assert.equal(r.d.state.color, 1);
  r.click(); assert.equal(r.d.state.on, false); assert.equal(r.d.light(), '#000000');
});

test('cronómetro mide tiempos originales del toque y reinicia', () => {
  const r = rig({ lastApp: 'cronometro' }); r.double();
  const start = r.now();
  r.click(); r.wait(2200);
  const stop = r.now(); r.click();
  assert.equal(r.d.state.phase, 'paused'); assert.equal(r.d.state.elapsed, stop - start);
  const elapsed = r.d.state.elapsed;
  r.wait(3000); assert.equal(r.d.state.elapsed, elapsed);
  r.double(); assert.equal(r.d.state.elapsed, 0);
});

test('metrónomo registra tap tempo, no la latencia de doble clic', () => {
  const r = rig({ lastApp: 'metronomo' });
  r.double(); r.click(); r.wait(500 - 55 - DOUBLE_MS); r.click();
  assert.equal(r.d.state.bpm, 120);
  r.wait(1000 - 55 - DOUBLE_MS); r.click();
  assert.equal(r.d.state.bpm, 60);
  r.double(); assert.equal(r.d.state.running, true);
  r.double(); assert.equal(r.d.state.running, false);
});

test('reflejos mide el instante de tocar, incluso antes de la luz o justo al caducar', () => {
  const r = rig({ lastApp: 'reflejos', random: () => 0 });
  r.double(); r.double();
  r.wait(r.d.state.greenAt - r.now() - 20); r.click();
  assert.equal(r.d.state.phase, 'early');
  r.double(); r.wait(r.d.state.greenAt - r.now() + 180); r.click();
  assert.equal(r.d.state.ms, 180); assert.equal(r.d.state.score, 5);
  r.double(); r.wait(r.d.state.greenAt - r.now() + 9990); r.click();
  assert.equal(r.d.state.ms, 9990); assert.equal(r.d.state.score, 1);
  r.double(); r.wait(r.d.state.greenAt - r.now() + 10000);
  assert.equal(r.d.state.phase, 'miss');
});

test('selector mantiene un color fijo distinto para cada app e informa cantidades dentro de ellas', () => {
  const r = rig();
  const colors = new Set();
  for (const app of APPS) {
    assert.equal(r.d.snapshot().selected.id, app.id);
    colors.add(app.color);
    for (let i = 0; i < 10; i++) {
      r.wait(517); assert.equal(r.d.light(), app.color);
    }
    r.click();
  }
  assert.equal(colors.size, 6);
  assert.equal(r.d.snapshot().selected.id, APPS[0].id);
  r.double(); r.wait(300);
  assert.notEqual(r.d.light(), APPS[0].color);
  assert.equal(pattern(countSegments(2, '#fff'), 0), '#fff');
  assert.equal(pattern(countSegments(0, '#fff'), 600), '#fff');
});

test('entrada HTML y adaptador DOM: puntero, teclado, apagado y persistencia', () => {
  const fs = require('node:fs');
  const path = require('node:path');
  const vm = require('node:vm');
  const base = path.join(__dirname, '..');
  const html = fs.readFileSync(path.join(base, 'un-pixel/index.html'), 'utf8');
  assert.match(fs.readFileSync(path.join(base, 'index.html'), 'utf8'), /href="un-pixel\/index\.html"/);
  assert.match(html, /<button id="pixel"/);
  assert.equal((html.match(/<button\b/g) || []).length, 1);
  const scripts = [...html.matchAll(/<script src="([^"]+)"><\/script>/g)].map(m => m[1]);
  assert.deepEqual(scripts, ['model.js', 'ui.js']);
  let now = 0, raf;
  function target() {
    const listeners = {};
    return {
      addEventListener(type, cb) { listeners[type] = cb; },
      fire(type, details = {}) { listeners[type]?.({ preventDefault() {}, ...details }); }
    };
  }
  const element = Object.assign(target(), {
    classList: { add() {}, remove() {} }, focus() {}, setPointerCapture() {},
    style: { setProperty() {} }
  });
  const debug = { open: true }, state = { textContent: '' };
  const dom = Object.assign(target(), { getElementById: id => ({ pixel: element, debug, state }[id]) });
  const stored = new Map();
  const context = vm.createContext({
    document: dom, window: target(), performance: { now: () => now },
    localStorage: { getItem: key => stored.get(key), setItem: (key, value) => stored.set(key, value) },
    requestAnimationFrame: cb => { raf = cb; }
  });
  // Browser window exposes globals. Avoid coupling the adapter to a Node require.
  context.window = context; context.addEventListener = () => {};
  for (const script of scripts) vm.runInContext(fs.readFileSync(path.join(base, 'un-pixel', script), 'utf8'), context);
  const get = () => JSON.parse(state.textContent);
  const tick = ms => { now += ms; raf(); };
  const tap = () => {
    element.fire('pointerdown', { isPrimary: true, button: 0, pointerId: 7 });
    tick(50); element.fire('pointerup', { pointerId: 7 }); tick(30);
  };
  tap(); tick(300);
  assert.equal(get().selected.id, 'lampara');
  tap(); tap(); tick(300);
  assert.equal(get().app, 'lampara');
  assert.equal(stored.get('tacmag.un-pixel.last-app'), 'lampara');
  element.fire('keydown', { key: ' ', repeat: false });
  tick(60); element.fire('keyup', { key: ' ' }); tick(300);
  assert.equal(get().state.on, true);
  element.fire('keydown', { key: 'Enter', repeat: false });
  tick(POWER_MS + 10); element.fire('keyup', { key: 'Enter' }); tick(300);
  assert.equal(get().mode, 'off');
});

test('expresiones recorre catorce estados RGB, doble reinicia y el selector es blanco fijo', () => {
  const r = rig({ lastApp: 'expresiones' });
  assert.equal(r.d.light(), '#ffffff');
  r.wait(5000); assert.equal(r.d.light(), '#ffffff');
  r.double(); assert.equal(r.d.app, 'expresiones');
  const variants = new Set();
  for (const [i, expression] of EXPRESSIONS.entries()) {
    assert.equal(r.d.state.index, i);
    const colors = new Set();
    for (let t = 0; t < 5000; t += 50) {
      const color = expression.light(t);
      assert.match(color, /^#[0-9a-f]{6}$/i);
      colors.add(color);
    }
    assert.ok(expression.id === "listo" ? colors.size === 1 : colors.size > 1, expression.id);
    assert.ok(["emocion", "interfaz"].includes(expression.kind));
    variants.add(expression.id);
    const before = r.d.state.since;
    r.wait(500); r.double();
    assert.equal(r.d.state.index, i); assert.ok(r.d.state.since > before);
    r.click();
  }
  assert.equal(variants.size, 14);
  assert.equal(r.d.state.index, 0);
  r.power(); assert.equal(r.d.light(), '#000000');
  r.power(); assert.equal(r.d.light(), '#ffffff');
});

test('catálogo visible coincide con los IDs y nombres, y señales funcionales son distinguibles', () => {
  const fs = require('node:fs');
  const html = fs.readFileSync(require('node:path').join(__dirname, '../un-pixel/index.html'), 'utf8');
  assert.deepEqual([...html.matchAll(/data-expression-id="([^"]+)"><b>([^<]+)<\/b>/g)].map(m => [m[1], m[2].replace(/\.$/, '')]), EXPRESSIONS.map(e => [e.id, e.name]));
  const e = Object.fromEntries(EXPRESSIONS.map(e => [e.id, e.light]));
  assert.equal(e.aceptado(0), '#ffffff'); assert.equal(e.aceptado(150), '#000000');
  assert.equal(e.rechazo(0), '#ef4444'); assert.equal(e.rechazo(200), '#000000');
  assert.equal(e.rechazo(350), '#ef4444'); assert.equal(e.rechazo(480), '#000000');
  assert.equal(e.alarma(0), '#ef4444'); assert.equal(e.alarma(200), '#000000');
  assert.equal(e.alarma(400), '#ef4444');
  assert.equal(e.listo(8000), '#22c55e');
  assert.notEqual(e.progreso(0), e.progreso(3000));
});

test('temporizador: un clic iniciado 100 ms antes del vencimiento suma un minuto', () => {
  const r = rig(); r.double(); r.double();
  const ends = r.d.state.ends;
  r.wait(ends - r.now() - 100); r.click();
  assert.equal(r.d.state.phase, 'running');
  assert.equal(r.d.state.ends, ends + 60000);
});

test('cronómetro: un clic iniciado 100 ms antes de 9:59 pausa sin reiniciar', () => {
  const r = rig({ lastApp: 'cronometro' }); r.double(); r.click();
  const started = r.d.state.started;
  r.wait(started + 599000 - r.now() - 100); r.click();
  assert.equal(r.d.state.phase, 'paused');
  assert.equal(r.d.state.elapsed, 598900);
});

test('contexto del primer toque se conserva en doble clic y se descarta al cancelar o mantener', () => {
  const events = [];
  const g = new Gestures((type, at, context) => events.push([type, at, context]));
  g.down(0, 'primero'); g.up(55);
  g.down(120, 'segundo'); g.up(175);
  assert.deepEqual(events, [['double', 0, 'primero']]);
  g.down(500, 'cancelado'); g.up(555); g.cancel(); g.tick(900);
  assert.equal(events.length, 1);
  g.down(1000, 'largo'); g.tick(1000 + POWER_MS); g.up(1100 + POWER_MS);
  assert.deepEqual(events, [['double', 0, 'primero'], ['power', 1000 + POWER_MS, undefined]]);
  g.down(3000, 'siguiente'); g.up(3055); g.tick(3300);
  assert.deepEqual(events.at(-1), ['click', 3000, 'siguiente']);
});

test('casos al límite exacto y cancelación no deshacen una transición automática', () => {
  const timer = rig(); timer.double(); timer.double();
  timer.wait(timer.d.state.ends - timer.now());
  assert.equal(timer.d.state.phase, 'alarm');
  timer.click(); assert.equal(timer.d.state.phase, 'edit');

  const chrono = rig({ lastApp: 'cronometro' }); chrono.double(); chrono.click();
  chrono.wait(chrono.d.state.started + 599000 - chrono.now());
  assert.equal(chrono.d.state.phase, 'paused');
  chrono.click(); assert.equal(chrono.d.state.phase, 'running'); assert.equal(chrono.d.state.elapsed, 0);

  const r = rig(); r.double(); r.double();
  r.wait(r.d.state.ends - r.now() - 100); r.press(55); r.d.cancel(); r.wait(500);
  assert.equal(r.d.state.phase, 'alarm');
});
