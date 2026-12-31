'use strict';

const COLS = 20;
const ROWS = 10;
const { Mesh, FONT_3X5 } = window.PixelesModel;
const { createCoordinator } = window.TacMagCoordinator;
const coordinatedApps = window.TacMagCoordinatedApps;

const gridEl = document.getElementById('rejilla');
const logEl = document.getElementById('log');
const infoEl = document.getElementById('info-pixel');
const helpEl = document.getElementById('ayuda-herramienta');

let tool = 'tocar';
let currentApp = 'intermitente';
let paused = false;
let speed = 1;
let selected = null; // {x, y}
let painting = false;
let coordinator = null;
let coordinatedApp = null;
let coordinatedSignature = '';

function coordinatedPixels() {
  return mesh.screenPixels();
}

function coordinatedModules() {
  return mesh.modules();
}

function syncCoordinator() {
  if (!coordinator) return;
  const pixels = coordinatedPixels();
  const modules = coordinatedModules();
  const signature = pixels.map((p) => `${p.id}:${p.x},${p.y}:${p.type}`).join('|') +
    '#' + modules.map((m) => `${m.id}:${m.type}`).join('|');
  if (signature !== coordinatedSignature) {
    coordinatedSignature = signature;
    coordinator.setPixels(pixels);
    coordinator.setModules(modules);
  }
}

function startCoordinator(appId) {
  mesh.clearExternalOrders();
  coordinator = null;
  coordinatedApp = null;
  coordinatedSignature = '';
  const COORDINATED = ['tres-en-raya', 'un-pixel', 'letras', 'reloj',
    'temporizador', 'dado', 'semaforo', 'dibujo', 'simon', 'mezclador', 'metronomo', 'ambiente', 'presencia', 'invaders'];
  if (!COORDINATED.includes(appId)) return false;
  const pixels = coordinatedPixels();
  if (!pixels.some((p) => p.type === 'maestro' || p.type === 'usb')) return false;
  coordinator = createCoordinator({
    pixels,
    modules: coordinatedModules(),
    font: FONT_3X5,
    nowMs: mesh.now,
    sendLight: (id, order) => mesh.setExternalOrder(id, order),
    log: (message) => mesh.log(message)
  });
  coordinatedSignature = pixels.map((p) => `${p.id}:${p.x},${p.y}:${p.type}`).join('|') +
    '#' + coordinatedModules().map((m) => `${m.id}:${m.type}`).join('|');
  const factories = {
    'tres-en-raya': coordinatedApps.tresEnRaya,
    'un-pixel': coordinatedApps.intelliLamp,
    reloj: coordinatedApps.reloj,
    temporizador: coordinatedApps.temporizador,
    dado: coordinatedApps.dado,
    semaforo: coordinatedApps.semaforo,
    dibujo: coordinatedApps.dibujo,
    simon: coordinatedApps.simon,
    mezclador: coordinatedApps.mezclador,
    metronomo: coordinatedApps.metronomo,
    ambiente: coordinatedApps.ambiente,
    presencia: coordinatedApps.presencia,
    invaders: coordinatedApps.invaders
  };
  if (appId === 'letras') {
    coordinatedApp = coordinatedApps.letras(
      coordinator.tacmag,
      (document.getElementById('texto').value || 'HOLA').toUpperCase()
    );
  } else coordinatedApp = factories[appId](coordinator.tacmag);
  return true;
}

const mesh = new Mesh({
  messageDelayMs: 30,
  onLog: (message) => {
    const li = document.createElement('li');
    li.textContent = message;
    logEl.appendChild(li);
    while (logEl.children.length > 80) logEl.removeChild(logEl.firstChild);
    logEl.scrollTop = logEl.scrollHeight;
  }
});

// Construir celdas una sola vez y actualizarlas en cada fotograma.
const cells = [];
for (let y = 0; y < ROWS; y += 1) {
  for (let x = 0; x < COLS; x += 1) {
    const cell = document.createElement('div');
    cell.className = 'celda';
    cell.dataset.x = x;
    cell.dataset.y = y;
    cell.setAttribute('role', 'gridcell');
    cell.innerHTML = '<span class="coord"></span><span class="tipo"></span>';
    gridEl.appendChild(cell);
    cells.push(cell);
  }
}

let touchedId = null; // píxel con el dedo puesto (herramienta tocar)
function releaseTouched() {
  if (coordinator && touchedId !== null) coordinator.release(touchedId);
  touchedId = null;
}

function applyTool(x, y) {
  selected = { x, y };
  if (tool === 'tocar') {
    const node = mesh.nodeAt(x, y);
    if (coordinator && node && node.powered) {
      if (touchedId !== node.id) {
        // Deslizar: pulsar el siguiente ANTES de soltar el anterior,
        // como hace un dedo real sobre dos sensores vecinos. Si se
        // suelta primero, la app ve un toque nuevo y, p. ej., dibujo
        // cicla el color en vez de pintar con el pincel.
        const previousId = touchedId;
        coordinator.touch(node.id);
        touchedId = node.id;
        if (previousId !== null) coordinator.release(previousId);
      }
    } else mesh.touchAt(x, y);
  } else if (tool === 'retirar') {
    mesh.removePixel(x, y);
  } else if (!mesh.nodeAt(x, y)) {
    const node = mesh.addPixel(x, y, tool);
    if (node) {
      // Un maestro/USB nuevo recibe la aplicación actual y la propaga.
      // Un esclavo solo la aprende si está conectado a una componente
      // alimentada; aislado o sin maestro/USB permanece apagado.
      if (node.type === 'maestro' || node.type === 'usb') {
        mesh.loadApp(currentApp, document.getElementById('texto').value || 'HOLA');
      }
    }
  }
  if (coordinator) syncCoordinator();
  else if (currentApp !== 'intermitente' && currentApp !== 'onda') startCoordinator(currentApp);
  render();
}

gridEl.addEventListener('pointerdown', (event) => {
  const cell = event.target.closest('.celda');
  if (!cell) return;
  painting = true;
  applyTool(Number(cell.dataset.x), Number(cell.dataset.y));
});
gridEl.addEventListener('pointerover', (event) => {
  if (!painting) return;
  const cell = event.target.closest('.celda');
  if (cell) applyTool(Number(cell.dataset.x), Number(cell.dataset.y));
});
window.addEventListener('pointerup', () => { painting = false; releaseTouched(); });

const HELP = {
  tocar: 'Pulsa un píxel para tocarlo. En el intermitente lo enciende o apaga; en la onda el toque se propaga; en tres en raya coloca X u O por turnos; en un píxel, cada toque cambia de modo.',
  esclavo: 'Pulsa o arrastra sobre celdas vacías para añadir píxeles esclavos durante la ejecución.',
  maestro: 'Añade un píxel maestro alimentado por USB: ejecuta la aplicación Lua. Sin USB necesitaría módulos batería.',
  usb: 'Añade un píxel alimentado por USB. También sirve como puerta de entrada de la aplicación.',
  bateria: 'Añade un módulo batería: alimenta la malla sin ocupar celda de pantalla. Pueden ponerse varias.',
  sonido: 'Añade un módulo sonido: capacidad anunciada al maestro, no ocupa celda de pantalla.',
  radio: 'Añade un módulo radio Bluetooth/Wi-Fi opcional: no ocupa celda de pantalla.',
  presencia: 'Añade un módulo presencia: detecta paso/movimiento sin ocupar celda. Usa «Simular paso».',
  retirar: 'Pulsa un píxel para retirarlo en caliente y ver cómo se reorganiza la malla.'
};

document.querySelectorAll('.tool-btn').forEach((button) => {
  button.addEventListener('click', () => {
    tool = button.dataset.tool;
    document.querySelectorAll('.tool-btn').forEach((b) => b.classList.toggle('activa', b === button));
    helpEl.textContent = HELP[tool];
  });
});

function sceneSimon() {
  clearMesh();
  for (let y = 3; y < 7; y += 1) {
    for (let x = 8; x < 12; x += 1) {
      mesh.addPixel(x, y, x === 8 && y === 3 ? 'maestro' : 'esclavo');
    }
  }
  selected = { x: 8, y: 3 };
}

function simonMeshIsSuitable() {
  const pixels = mesh.screenPixels();
  if (!pixels.some((p) => p.type === 'maestro' || p.type === 'usb')) return false;
  if (pixels.length < 4) return false;
  const xs = pixels.map((p) => p.x);
  const ys = pixels.map((p) => p.y);
  const minX = Math.min(...xs); const minY = Math.min(...ys);
  const width = Math.max(...xs) - minX + 1;
  const height = Math.max(...ys) - minY + 1;
  if (width < 2 || height < 2) return false;
  const seen = new Set(pixels.map((p) =>
    ((p.x - minX) * 2 >= width ? 1 : 0) +
    ((p.y - minY) * 2 >= height ? 2 : 0) + 1));
  return [1, 2, 3, 4].every((q) => seen.has(q));
}

function sceneMezclador() {
  clearMesh();
  for (let y = 3; y < 6; y += 1) {
    for (let x = 8; x < 11; x += 1) {
      mesh.addPixel(x, y, x === 9 && y === 4 ? 'maestro' : 'esclavo');
    }
  }
  selected = { x: 9, y: 4 };
}

function mezcladorMeshIsSuitable() {
  const pixels = mesh.screenPixels();
  if (!pixels.some((p) => p.type === 'maestro' || p.type === 'usb')) return false;
  const xs = pixels.map((p) => p.x); const ys = pixels.map((p) => p.y);
  return pixels.length === 9
    && Math.max(...xs) - Math.min(...xs) === 2
    && Math.max(...ys) - Math.min(...ys) === 2;
}

function sceneAmbiente() {
  clearMesh();
  for (let y = 2; y < 7; y += 1) {
    for (let x = 7; x < 12; x += 1) {
      mesh.addPixel(x, y, x === 9 && y === 4 ? 'maestro' : 'esclavo');
    }
  }
  selected = { x: 9, y: 4 };
}

function scenePresencia() {
  clearMesh();
  for (let y = 2; y < 7; y += 1) {
    for (let x = 7; x < 12; x += 1) {
      mesh.addPixel(x, y, x === 9 && y === 4 ? 'maestro' : 'esclavo');
    }
  }
  mesh.addPixel(12, 4, 'presencia');
  selected = { x: 12, y: 4 };
}


function sceneInvaders() {
  clearMesh();
  for (let y = 3; y < 7; y += 1) {
    for (let x = 8; x < 11; x += 1) {
      mesh.addPixel(x, y, x === 9 && y === 6 ? 'maestro' : 'esclavo');
    }
  }
  selected = { x: 9, y: 6 };
}

function invadersMeshIsSuitable() {
  const pixels = mesh.screenPixels();
  if (!pixels.some((p) => p.type === 'maestro' || p.type === 'usb')) return false;
  const xs = pixels.map((p) => p.x); const ys = pixels.map((p) => p.y);
  return pixels.length === 12
    && Math.max(...xs) - Math.min(...xs) === 2
    && Math.max(...ys) - Math.min(...ys) === 3;
}

function setApp(appId) {
  // Simon necesita cuatro cuadrantes y un maestro. Si la escena actual
  // no sirve (p. ej. los tres píxeles iniciales en fila), preparar una
  // 4x4 en vez de abrir una app que parece muerta.
  if (appId === 'simon' && !simonMeshIsSuitable()) sceneSimon();
  if (appId === 'mezclador' && !mezcladorMeshIsSuitable()) sceneMezclador();
  if (appId === 'invaders' && !invadersMeshIsSuitable()) sceneInvaders();
  if (appId === 'ambiente' &&
      !mesh.screenPixels().some((p) => p.type === 'maestro' || p.type === 'usb')) {
    sceneAmbiente();
  }
  if (appId === 'presencia' &&
      (!mesh.screenPixels().some((p) => p.type === 'maestro' || p.type === 'usb') ||
       !mesh.modules().some((m) => m.type === 'presencia'))) {
    scenePresencia();
  }
  currentApp = appId;
  document.querySelectorAll('.app-btn').forEach((b) =>
    b.classList.toggle('activa', b.dataset.app === appId));
  const entryPoints = mesh.loadApp(appId, document.getElementById('texto').value || 'HOLA');
  const coordinated = startCoordinator(appId);
  const li = document.createElement('li');
  li.textContent = entryPoints
    ? (coordinated
      ? `Aplicación «${appId}» ejecutada por el maestro/coordinador; los píxeles reciben órdenes de luz.`
      : `Aplicación «${appId}» entregada a ${entryPoints} píxel(es) maestro/USB; se propaga por vecinos.`)
    : `Aplicación «${appId}» no entregada: no hay ningún maestro/USB que alimente la malla.`;
  logEl.appendChild(li);
  if (appId === 'mezclador') {
    helpEl.textContent = 'Mezclador: arrastra desde el centro (marcado en blanco) a la izquierda +rojo, a la derecha +azul, arriba +verde, abajo −luminosidad. El movimiento contrario disminuye; de abajo al centro sube la luminosidad.';
  }
  if (appId === 'ambiente') {
    helpEl.textContent = 'Ambiente: el color cambia muy lentamente. Toque corto cambia de paleta; toque largo pausa o reanuda.';
  }
  if (appId === 'presencia') {
    helpEl.textContent = 'Presencia: panel apagado en reposo. Pulsa «Simular paso» y se enciende 30 s; sin módulo degrada a ambiente tenue.';
  }
  if (appId === 'invaders') {
    helpEl.textContent = 'Invaders 3×4: la fila inferior es izquierda, disparo y derecha; la nave cian está sobre su botón. Derriba los verdes antes de que lleguen abajo.';
  }
  if (appId === 'simon') {
    helpEl.textContent = 'Simon: los cuadrantes se encienden por turnos. Toca cualquier píxel para empezar, mira la secuencia y repítela tocando los cuadrantes.';
  }
  render();
}

document.querySelectorAll('.app-btn').forEach((button) => {
  button.addEventListener('click', () => setApp(button.dataset.app));
});

document.getElementById('aplicar-texto').addEventListener('click', () => {
  const text = document.getElementById('texto').value.trim() || 'HOLA';
  if (currentApp !== 'letras') setApp('letras');
  mesh.setText(text.toUpperCase());
  if (coordinatedApp && coordinatedApp.setText) coordinatedApp.setText(text.toUpperCase());
});

function clearMesh() {
  coordinator = null;
  coordinatedApp = null;
  coordinatedSignature = '';
  mesh.clear();
  selected = null;
}

function sceneIntermitente() {
  clearMesh();
  mesh.addPixel(8, 4, 'maestro');
  mesh.addPixel(9, 4, 'esclavo');
  mesh.addPixel(10, 4, 'esclavo');
  selected = { x: 9, y: 4 };
  setApp('intermitente');
}

function sceneOnda() {
  clearMesh();
  for (let y = 2; y < 7; y += 1) {
    for (let x = 7; x < 12; x += 1) {
      mesh.addPixel(x, y, x === 9 && y === 4 ? 'maestro' : 'esclavo');
    }
  }
  selected = { x: 9, y: 4 };
  setApp('onda');
}

function sceneLetras() {
  clearMesh();
  for (let y = 2; y < 7; y += 1) {
    for (let x = 2; x < 18; x += 1) {
      mesh.addPixel(x, y, x === 2 && y === 2 ? 'maestro' : (x === 17 && y === 6 ? 'usb' : 'esclavo'));
    }
  }
  selected = { x: 2, y: 2 };
  setApp('letras');
}

function sceneTresEnRaya() {
  clearMesh();
  for (let y = 3; y < 6; y += 1) {
    for (let x = 8; x < 11; x += 1) {
      mesh.addPixel(x, y, x === 9 && y === 4 ? 'maestro' : 'esclavo');
    }
  }
  selected = { x: 9, y: 4 };
  setApp('tres-en-raya');
}

function sceneUnPixel() {
  clearMesh();
  mesh.addPixel(9, 4, 'maestro');
  selected = { x: 9, y: 4 };
  setApp('un-pixel');
}

document.getElementById('escena-intermitente').addEventListener('click', sceneIntermitente);
document.getElementById('escena-onda').addEventListener('click', sceneOnda);
document.getElementById('escena-letras').addEventListener('click', sceneLetras);
document.getElementById('escena-tres-en-raya').addEventListener('click', sceneTresEnRaya);
document.getElementById('escena-un-pixel').addEventListener('click', sceneUnPixel);
document.getElementById('simular-paso').addEventListener('click', () => {
  if (!coordinator || !coordinator.motion(1)) {
    mesh.log('Simular paso: no hay módulo presencia en la malla coordinada.');
  }
  render();
});
document.getElementById('limpiar').addEventListener('click', () => { clearMesh(); render(); });

const pauseBtn = document.getElementById('pausa');
pauseBtn.addEventListener('click', () => {
  paused = !paused;
  pauseBtn.textContent = paused ? '▶ Seguir' : '⏸ Pausar';
});
document.getElementById('velocidad').addEventListener('change', (event) => {
  speed = Number(event.target.value);
});

function dimColor(hex, brightness) {
  const match = /^#([0-9a-f]{6})$/i.exec(hex || '');
  if (!match) return hex;
  const value = parseInt(match[1], 16);
  // Suelo del 8 % para que un píxel tenue siga distinguiéndose del
  // apagado; el destello a brillo 1 se ve a plena intensidad. Sin
  // esto, Simon parecía no hacer nada: tenue y destello se pintaban
  // exactamente igual.
  const scale = 0.08 + 0.92 * Math.max(0, Math.min(1, brightness == null ? 1 : brightness));
  const channel = (shift) => Math.round(((value >> shift) & 255) * scale);
  return `rgb(${channel(16)}, ${channel(8)}, ${channel(0)})`;
}

function render() {
  const byPosition = new Map();
  for (const node of mesh.snapshot()) {
    byPosition.set(`${node.position.x},${node.position.y}`, node);
  }
  for (const cell of cells) {
    const x = Number(cell.dataset.x);
    const y = Number(cell.dataset.y);
    const node = byPosition.get(`${x},${y}`);
    cell.className = 'celda';
    const coordEl = cell.querySelector('.coord');
    const typeEl = cell.querySelector('.tipo');
    if (!node) {
      cell.style.background = '';
      cell.style.color = '';
      coordEl.textContent = '';
      typeEl.textContent = '';
      continue;
    }
    cell.classList.add('pixel', node.type);
    if (node.isModule) cell.classList.add('modulo');
    if (!node.powered) cell.classList.add('sin-energia');
    if (node.light.on) cell.classList.add('encendido');
    if (selected && selected.x === x && selected.y === y) cell.classList.add('seleccionada');
    cell.style.background = node.light.on
      ? dimColor(node.light.color, node.light.brightness)
      : (node.powered ? '#111827' : '#030712');
    cell.style.color = node.light.color;
    coordEl.textContent = !node.isModule && node.coord ? `${node.coord.x},${node.coord.y}` : '';
    typeEl.textContent = { maestro: 'M', usb: '⏚', bateria: '🔋', sonido: '🔊', radio: '📶', presencia: '🚶' }[node.type] || '';
    cell.title = `${node.id} · ${node.typeLabel}${node.powered ? '' : ' · sin alimentación'}`;
  }

  document.getElementById('stat-pixeles').textContent =
    `${mesh.screenPixels().length} + ${mesh.modules().length} módulos`;
  document.getElementById('stat-mensajes').textContent = mesh.messagesSent;
  document.getElementById('stat-tiempo').textContent =
    `${(mesh.now / 1000).toFixed(1).replace('.', ',')} s`;

  if (selected) {
    const node = mesh.nodeAt(selected.x, selected.y);
    if (node) {
      const s = node.snapshot();
      infoEl.textContent = [
        `${s.id} · ${s.typeLabel}`,
        `Alimentación: ${s.powered ? 'sí' : 'no (sin USB ni batería en su componente)'}`,
        s.isModule
          ? 'Capacidad, no celda de pantalla'
          : `Coordenada aprendida: ${s.coord ? `(${s.coord.x}, ${s.coord.y})` : '—'}`,
        `Vecinos: ${s.neighbors.length ? s.neighbors.join(', ') : 'ninguno'}`,
        s.isModule ? 'Aplicación: — (releva mensajes)' : `Aplicación: ${s.app.id} (v${s.app.version})`,
        `Nodos conocidos por gossip: ${s.knownCount}`,
        !s.isModule && s.bounds ? `Forma aprendida: ${s.bounds.width}×${s.bounds.height}` : 'Forma aprendida: —',
        `Mensajes enviados por este píxel: ${s.messageCount}`
      ].join('\n');
    } else {
      infoEl.textContent = 'Celda vacía. Añade un píxel con las herramientas.';
    }
  }
}

let last = performance.now();
function frame(now) {
  const dt = Math.min(100, now - last);
  last = now;
  if (!paused) {
    mesh.tick(dt * speed);
    if (coordinator) {
      syncCoordinator();
      // Señal de vida del dedo: repetir el pulsado, como el esclavo.
      if (touchedId !== null) coordinator.refresh(touchedId);
      coordinator.tick(mesh.now);
    }
  }
  render();
  requestAnimationFrame(frame);
}

sceneIntermitente();
requestAnimationFrame(frame);
