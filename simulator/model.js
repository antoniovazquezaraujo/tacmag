/*
 * Modelo distribuido del simulador de TacMag.
 *
 * La clase Mesh representa el mundo físico: coloca piezas, crea enlaces
 * entre aristas vecinas y transporta mensajes con un pequeño retardo.
 * Cada PixelNode es independiente: no consulta la rejilla global ni el
 * estado de otros nodos. Solo conoce sus puertos, los mensajes que recibe,
 * su reloj local y la información que aprende por gossip de sus vecinos.
 *
 * La alimentación sí es física: una componente solo funciona si contiene
 * una fuente (módulo USB o batería encendida).
 * Sin fuente de energía, los esclavos no se encienden, no responden a
 * toques y no envían mensajes. Batería/sonido/radio son módulos de
 * capacidad: ocupan sitio físico y relevan mensajes, pero no son
 * celdas de pantalla ni entran en la forma que ve la aplicación
 * (docs/actual/modulos.md).
 */
(function (global) {
  'use strict';

  const DIRECTIONS = {
    norte: { dx: 0, dy: -1, opposite: 'sur' },
    este: { dx: 1, dy: 0, opposite: 'oeste' },
    sur: { dx: 0, dy: 1, opposite: 'norte' },
    oeste: { dx: -1, dy: 0, opposite: 'este' }
  };
  const DIRECTION_NAMES = Object.keys(DIRECTIONS);
  const TYPE_RANK = { esclavo: 1, usb: 0, maestro: 3, bateria: 0, sonido: 0, radio: 0 };
  const MODULE_TYPES = new Set(['usb', 'bateria', 'sonido', 'radio']);
  const POWER_SOURCE_TYPES = new Set(['usb', 'bateria']);
  function isModuleType(type) { return MODULE_TYPES.has(type); }
  function isScreenType(type) { return !isModuleType(type); }
  const framework = typeof module !== 'undefined' && module.exports
    ? require('./framework.js')
    : global.TacMagFramework;
  const appDefinitions = (typeof module !== 'undefined' && module.exports
    ? require('./apps.js')
    : global.TacMagApps).apps;
  const TYPE_LABEL = {
    esclavo: 'Esclavo',
    maestro: 'Maestro (Lua)',
    usb: 'Pasarela USB-C',
    bateria: 'Módulo batería (no pantalla)',
    sonido: 'Módulo sonido (no pantalla)',
    radio: 'Módulo radio (no pantalla)'
  };

  const FONT_3X5 = {
    A: ['010','101','111','101','101'], B: ['110','101','110','101','110'],
    C: ['011','100','100','100','011'], D: ['110','101','101','101','110'],
    E: ['111','100','110','100','111'], F: ['111','100','110','100','100'],
    G: ['011','100','101','101','011'], H: ['101','101','111','101','101'],
    I: ['111','010','010','010','111'], J: ['001','001','001','101','010'],
    K: ['101','110','100','110','101'], L: ['100','100','100','100','111'],
    M: ['101','111','111','101','101'], N: ['101','111','111','111','101'],
    O: ['010','101','101','101','010'], P: ['110','101','110','100','100'],
    Q: ['010','101','101','110','011'], R: ['110','101','110','101','101'],
    S: ['011','100','010','001','110'], T: ['111','010','010','010','010'],
    U: ['101','101','101','101','111'], V: ['101','101','101','101','010'],
    W: ['101','101','111','111','101'], X: ['101','101','010','101','101'],
    Y: ['101','101','010','010','010'], Z: ['111','001','010','100','111'],
    '0': ['111','101','101','101','111'], '1': ['010','110','010','010','111'],
    '2': ['110','001','010','100','111'], '3': ['110','001','010','001','110'],
    '4': ['101','101','111','001','001'], '5': ['111','100','110','001','110'],
    '6': ['011','100','110','101','010'], '7': ['111','001','010','010','010'],
    '8': ['010','101','010','101','010'], '9': ['010','101','011','001','110'],
    ' ': ['000','000','000','000','000'], '!': ['010','010','010','000','010'],
    '?': ['110','001','010','000','010'], '.': ['000','000','000','000','010'],
    '-': ['000','000','111','000','000']
  };

  function clone(value) {
    return value === undefined ? undefined : JSON.parse(JSON.stringify(value));
  }

  function emptyTicTacToe(appVersion) {
    return {
      appVersion,
      tablero: Array(9).fill(''),
      turno: 'X',
      ganador: '',
      lineaGanadora: []
    };
  }

  function ticTacToeWinner(tablero) {
    const lines = [
      [0, 1, 2], [3, 4, 5], [6, 7, 8],
      [0, 3, 6], [1, 4, 7], [2, 5, 8],
      [0, 4, 8], [2, 4, 6]
    ];
    for (const line of lines) {
      const [a, b, c] = line;
      if (tablero[a] && tablero[a] === tablero[b] && tablero[a] === tablero[c]) {
        return { ganador: tablero[a], lineaGanadora: line };
      }
    }
    if (tablero.every(Boolean)) return { ganador: 'empate', lineaGanadora: [] };
    return { ganador: '', lineaGanadora: [] };
  }

  function compareVersion(a, b) {
    if (!a) return -1;
    if (!b) return 1;
    if (a.counter !== b.counter) return a.counter - b.counter;
    return String(a.nodeId).localeCompare(String(b.nodeId));
  }

  class PixelNode {
    constructor({ id, type = 'esclavo', transport, log }) {
      this.id = id;
      this.type = Object.prototype.hasOwnProperty.call(TYPE_RANK, type) ? type : 'esclavo';
      this.isModule = isModuleType(this.type);
      this.transport = transport;
      this.log = log || function () {};
      this.now = 0;
      this.powered = POWER_SOURCE_TYPES.has(this.type);
      this.ports = {};
      for (const direction of DIRECTION_NAMES) {
        this.ports[direction] = { connected: false, neighborId: null, neighborType: null };
      }
      this.inbox = [];
      this.timers = [];
      this.timerSeq = 0;

      // Coordenadas relativas aprendidas por mensajes, no de la rejilla.
      this.coord = { x: 0, y: 0 };
      this.originId = id;
      this.originRank = TYPE_RANK[this.type];
      this.coordEpoch = 1;

      this.app = { id: 'intermitente', version: 0, texto: 'HOLA' };
      this.shared = {
        activo: { value: true, counter: 0, nodeId: 'sistema' },
        texto: { value: 'HOLA', counter: 0, nodeId: 'sistema' },
        partida: { value: emptyTicTacToe(0), counter: 0, nodeId: 'sistema' }
      };
      this.knownNodes = new Map(); // id -> {id,type,coord,seq,originatedAt}
      this.heartbeatSeq = 0;
      this.nextHeartbeatAt = 0;
      this.seenWaves = new Set();
      this.waveCounter = 0;
      this.light = { on: false, color: '#000000', brightness: 0 };
      this.lightUntil = 0;
      this.appState = {};
      this.messageCounter = 0;
      this.externalOrder = null;
      this.externalSince = 0;
      this.lastTouchAt = -Infinity;
      this.messageCount = 0;
      this._rememberSelf();
    }

    _rememberSelf(refreshHeartbeat) {
      if (this.isModule) return; // capacidad, no celda de pantalla
      const old = this.knownNodes.get(this.id);
      this.knownNodes.set(this.id, {
        id: this.id,
        type: this.type,
        coord: clone(this.coord),
        seq: this.heartbeatSeq,
        // Solo el latido periódico refresca la marca temporal; si cada
        // envío de gossip la renovara, los vecinos lo verían siempre como
        // información nueva y se produciría una tormenta de reenvíos.
        originatedAt: refreshHeartbeat || !old ? this.now : old.originatedAt
      });
    }

    neighbors() {
      return DIRECTION_NAMES.filter((d) => this.ports[d].connected);
    }

    send(direction, payload) {
      if (!this.ports[direction].connected) return false;
      this.messageCount += 1;
      return this.transport(this, direction, clone(payload));
    }

    sendToNeighbors(payload, exceptDirection) {
      let sent = 0;
      for (const direction of this.neighbors()) {
        if (direction !== exceptDirection && this.send(direction, payload)) sent += 1;
      }
      return sent;
    }

    schedule(delayMs, fn) {
      this.timers.push({ at: this.now + delayMs, seq: this.timerSeq++, fn });
    }

    receive(envelope) {
      this.inbox.push(envelope);
    }

    onNeighborConnected(direction) {
      this.ports[direction].connected = true;
      if (!this.powered) return;
      this.log(`${this.id}: vecino conectado por el ${direction}`);
      this.send(direction, { kind: 'hola', node: this.publicInfo() });
      this.sendGossip(direction);
    }

    setPowered(powered) {
      const changed = this.powered !== powered;
      this.powered = powered;
      if (!powered) {
        this.inbox = [];
        this.timers = [];
        this.lightUntil = 0;
        this.updateLight();
      } else if (changed) {
        this.nextHeartbeatAt = this.now + 400;
        this.log(`${this.id}: alimentación recuperada`);
        for (const direction of this.neighbors()) {
          this.send(direction, { kind: 'hola', node: this.publicInfo() });
          this.sendGossip(direction);
        }
        this.updateLight();
      }
      return changed;
    }

    onNeighborDisconnected(direction) {
      const neighborId = this.ports[direction].neighborId;
      this.ports[direction] = { connected: false, neighborId: null, neighborType: null };
      if (neighborId) this.knownNodes.delete(neighborId);
      if (!this.powered) return;
      this.log(`${this.id}: vecino retirado por el ${direction}`);
      // Avisar al resto para que las dimensiones aprendidas se recalculen.
      this.schedule(10, () => this.sendToNeighbors(this.gossipPayload()));
    }

    publicInfo() {
      return {
        id: this.id,
        type: this.type,
        coord: clone(this.coord),
        originId: this.originId,
        originRank: this.originRank,
        coordEpoch: this.coordEpoch,
        app: clone(this.app)
      };
    }

    gossipPayload({ full = false, entries = null, includeState = true } = {}) {
      this._rememberSelf();
      const payload = { kind: 'gossip', from: this.id, entries: [] };
      if (includeState) {
        payload.app = clone(this.app);
        payload.shared = clone(this.shared);
      }
      if (entries) payload.entries = entries.map(clone);
      else if (full) payload.entries = Array.from(this.knownNodes.values()).map(clone);
      else payload.entries = [clone(this.knownNodes.get(this.id))];
      return payload;
    }

    sendGossip(direction) {
      // A un vecino recién conectado se le cuenta todo lo aprendido; el
      // tráfico periódico solo lleva el latido propio y los cambios.
      const payload = this.gossipPayload({ full: Boolean(direction) });
      if (direction) return this.send(direction, payload);
      return this.sendToNeighbors(payload);
    }

    injectApp(appId, version, texto) {
      const changed = this.adoptApp({ id: appId, version, texto: texto || this.app.texto }, true);
      if (changed) {
        this.log(`${this.id}: aplicación «${appId}» recibida; propagando a vecinos`);
        this.sendToNeighbors(this.gossipPayload());
      }
      return changed;
    }

    adoptApp(app, force) {
      if (!app || (!force && app.version <= this.app.version)) return false;
      this.app = { id: app.id, version: app.version, texto: app.texto || 'HOLA' };
      this.shared = {
        activo: { value: true, counter: 0, nodeId: 'sistema' },
        texto: { value: this.app.texto, counter: 0, nodeId: 'sistema' },
        partida: { value: emptyTicTacToe(this.app.version), counter: 0, nodeId: 'sistema' }
      };
      this.seenWaves.clear();
      this.lightUntil = 0;
      this.appState = {};
      if (this.externalOrder) {
        const order = this.externalOrder;
        const light = framework.createLight(this.now);
        if (order.type === 'off') this.light = light.off();
        else if (order.type === 'light') this.light = light.color(order.color, { brightness: order.brightness });
        else if (order.type === 'pattern') this.light = light.preset(order.name, this.externalSince);
        else if (order.type === 'blink') {
          const phase = Math.floor((this.now - this.externalSince + (order.phase_ms || 0)) / Math.max(1, order.period_ms || 900));
          this.light = phase % 2 === 0 ? light.color(order.color) : light.off();
        } else if (order.type === 'breathe') {
          const cycle = Math.max(1, order.period_ms || 2400);
          const t = ((this.now - this.externalSince) % cycle) / cycle;
          const brightness = 0.15 + 0.8 * (0.5 - 0.5 * Math.cos(t * Math.PI * 2));
          this.light = light.color(order.color, { brightness });
        } else this.light = light.off();
        return this.light;
      }
      const definition = appDefinitions[this.app.id];
      if (definition && definition.setup) definition.setup(this.createContext());
      return true;
    }

    createContext() {
      const node = this;
      const bounds = this.bounds();
      return {
        app: { id: this.app.id, version: this.app.version },
        self: { id: this.id, type: this.type, powered: this.powered },
        state: this.appState,
        pos: clone(this.coord),
        shape: bounds ? {
          width: bounds.width,
          height: bounds.height,
          count: bounds.count,
          bounds: clone(bounds),
          isRectangle: bounds.count === bounds.width * bounds.height
        } : { width: 1, height: 1, count: 1, bounds: null, isRectangle: true },
        neighbors: {
          count: this.neighbors().length,
          list: () => node.neighbors().map((direction) => ({
            direction,
            id: node.ports[direction].neighborId,
            type: node.ports[direction].neighborType
          }))
        },
        time: { nowMs: this.now },
        light: framework.createLight(this.now),
        shared: {
          get(key) {
            return node.shared[key] ? clone(node.shared[key].value) : undefined;
          },
          setDefault(key, value) {
            if (!node.shared[key] || node.shared[key].counter === 0) {
              node.shared[key] = { value: clone(value), counter: 0, nodeId: 'sistema' };
            }
          },
          set(key, value) {
            const current = node.shared[key] || { counter: 0 };
            node.shared[key] = {
              value: clone(value),
              counter: current.counter + 1,
              nodeId: node.id
            };
            node.sendToNeighbors(node.gossipPayload());
          },
          update(key, fn) {
            this.set(key, fn(this.get(key)));
          }
        },
        send: {
          neighbors(message, options) {
            const opts = options || {};
            const send = () => node.sendToNeighbors(
              { kind: 'app-message', message: clone(message) },
              opts.except
            );
            if (opts.delayMs) node.schedule(opts.delayMs, send);
            else send();
          }
        },
        select: {
          region(region) {
            return {
              indexOfSelf() {
                const b = node.bounds();
                if (!b || !node.coord || b.width < region.width || b.height < region.height) return -1;
                const x = node.coord.x - b.minX - region.x;
                const y = node.coord.y - b.minY - region.y;
                if (x < 0 || x >= region.width || y < 0 || y >= region.height) return -1;
                return y * region.width + x;
              }
            };
          }
        },
        messageId() {
          return `${node.id}-${++node.messageCounter}-${node.now}`;
        },
        seen(id) {
          if (node.seenWaves.has(id)) return true;
          node.seenWaves.add(id);
          if (node.seenWaves.size > 200) {
            node.seenWaves = new Set(Array.from(node.seenWaves).slice(-100));
          }
          return false;
        },
        log(message) {
          node.log(`${node.id}: ${message}`);
        }
      };
    }

    touch() {
      if (this.isModule) {
        this.log(`${this.id}: módulo ${this.type}, no es celda táctil de pantalla`);
        return false;
      }
      if (!this.powered) {
        this.log(`${this.id}: toque ignorado, sin alimentación`);
        return false;
      }
      this.lastTouchAt = this.now;
      this.log(`${this.id}: toque detectado`);
      if (this.externalOrder) {
        const order = this.externalOrder;
        const light = framework.createLight(this.now);
        if (order.type === 'off') this.light = light.off();
        else if (order.type === 'light') this.light = light.color(order.color, { brightness: order.brightness });
        else if (order.type === 'pattern') this.light = light.preset(order.name, this.externalSince);
        else if (order.type === 'blink') {
          const phase = Math.floor((this.now - this.externalSince + (order.phase_ms || 0)) / Math.max(1, order.period_ms || 900));
          this.light = phase % 2 === 0 ? light.color(order.color) : light.off();
        } else if (order.type === 'breathe') {
          const cycle = Math.max(1, order.period_ms || 2400);
          const t = ((this.now - this.externalSince) % cycle) / cycle;
          const brightness = 0.15 + 0.8 * (0.5 - 0.5 * Math.cos(t * Math.PI * 2));
          this.light = light.color(order.color, { brightness });
        } else this.light = light.off();
        return this.light;
      }
      const definition = appDefinitions[this.app.id];
      if (definition && definition.onTouch) {
        definition.onTouch(this.createContext());
      }
      this.updateLight();
      return true;
    }

    ticTacToeIndex() {
      const bounds = this.bounds();
      if (!bounds || !this.coord || bounds.width < 3 || bounds.height < 3) return -1;
      const x = this.coord.x - bounds.minX;
      const y = this.coord.y - bounds.minY;
      if (x < 0 || x > 2 || y < 0 || y > 2) return -1;
      return y * 3 + x;
    }

    playTicTacToe() {
      const current = this.shared.partida;
      const game = clone(current.value);
      if (game.ganador) {
        this.shared.partida = {
          value: emptyTicTacToe(this.app.version),
          counter: current.counter + 1,
          nodeId: this.id
        };
        this.log(`${this.id}: nueva partida de tres en raya`);
        this.sendToNeighbors(this.gossipPayload());
        return true;
      }
      const index = this.ticTacToeIndex();
      if (index < 0) {
        this.log(`${this.id}: fuera del tablero 3×3 o forma aún no aprendida`);
        return false;
      }
      if (game.tablero[index]) {
        this.log(`${this.id}: casilla ocupada por ${game.tablero[index]}`);
        return false;
      }
      game.tablero[index] = game.turno;
      const result = ticTacToeWinner(game.tablero);
      game.ganador = result.ganador;
      game.lineaGanadora = result.lineaGanadora;
      if (!game.ganador) game.turno = game.turno === 'X' ? 'O' : 'X';
      this.shared.partida = {
        value: game,
        counter: current.counter + 1,
        nodeId: this.id
      };
      this.log(game.ganador
        ? `${this.id}: fin de la partida (${game.ganador})`
        : `${this.id}: juega ${game.tablero[index]}; turno de ${game.turno}`);
      this.sendToNeighbors(this.gossipPayload());
      return true;
    }

    activateWave(waveId, exceptDirection) {
      if (this.seenWaves.has(waveId)) return false;
      this.seenWaves.add(waveId);
      if (this.seenWaves.size > 200) {
        this.seenWaves = new Set(Array.from(this.seenWaves).slice(-100));
      }
      this.lightUntil = this.now + 320;
      this.schedule(90, () => {
        this.sendToNeighbors({ kind: 'onda', waveId }, exceptDirection);
      });
      return true;
    }

    setSharedText(text) {
      const current = this.shared.texto;
      this.shared.texto = { value: text, counter: current.counter + 1, nodeId: this.id };
      this.app.texto = text;
      this.sendToNeighbors(this.gossipPayload());
    }

    betterOrigin(rank, originId) {
      if (rank !== this.originRank) return rank > this.originRank;
      return String(originId) < String(this.originId);
    }

    adoptCoord(coord, originId, originRank, epoch, exceptDirection) {
      const changed = !this.coord || this.coord.x !== coord.x || this.coord.y !== coord.y ||
        this.originId !== originId || this.coordEpoch !== epoch;
      this.coord = clone(coord);
      this.originId = originId;
      this.originRank = originRank;
      this.coordEpoch = epoch;
      if (changed) this.heartbeatSeq += 1;
      this._rememberSelf(changed);
      if (changed) {
        this.sendToNeighbors({
          kind: 'coordenadas',
          originId,
          originRank,
          epoch,
          senderCoord: clone(this.coord)
        }, exceptDirection);
        this.schedule(5, () => this.sendToNeighbors(this.gossipPayload()));
      }
      return changed;
    }

    handleHello(direction, info) {
      this.ports[direction].neighborId = info.id;
      this.ports[direction].neighborType = info.type;
      if (info.app && info.app.version > this.app.version) this.adoptApp(info.app, false);
      if (!info.coord) return;
      const delta = DIRECTIONS[DIRECTIONS[direction].opposite];
      const derived = { x: info.coord.x + delta.dx, y: info.coord.y + delta.dy };
      if (this.betterOrigin(info.originRank, info.originId)) {
        this.adoptCoord(derived, info.originId, info.originRank, info.coordEpoch, direction);
      } else if (this.originId === info.originId && info.coordEpoch > this.coordEpoch) {
        this.adoptCoord(derived, info.originId, info.originRank, info.coordEpoch, direction);
      } else if (this.betterOrigin(this.originRank, this.originId) === false &&
                 (this.originRank > info.originRank ||
                  (this.originRank === info.originRank && String(this.originId) < String(info.originId)))) {
        // Nuestro origen gana: enseñar al vecino su coordenada en este sistema.
        this.coordEpoch += 1;
        this.send(direction, {
          kind: 'coordenadas',
          originId: this.originId,
          originRank: this.originRank,
          epoch: this.coordEpoch,
          senderCoord: clone(this.coord)
        });
      }
    }

    mergeGossip(payload, fromDirection) {
      let stateChanged = false;
      const changedEntries = [];
      if (payload.app && payload.app.version > this.app.version) {
        stateChanged = this.adoptApp(payload.app, false) || stateChanged;
      }
      if (payload.shared) {
        for (const key of Object.keys(payload.shared)) {
          if (key === 'partida' &&
              (!payload.shared[key].value ||
               payload.shared[key].value.appVersion !== this.app.version)) continue;
          if (compareVersion(payload.shared[key], this.shared[key]) > 0) {
            this.shared[key] = clone(payload.shared[key]);
            if (key === 'texto') this.app.texto = payload.shared[key].value;
            stateChanged = true;
          }
        }
      }
      if (Array.isArray(payload.entries)) {
        for (const entry of payload.entries) {
          if (!entry || entry.id === this.id || !entry.coord || isModuleType(entry.type)) continue;
          const old = this.knownNodes.get(entry.id);
          if (!old || entry.seq > old.seq ||
              (entry.seq === old.seq && entry.originatedAt > old.originatedAt)) {
            this.knownNodes.set(entry.id, clone(entry));
            changedEntries.push(entry);
          }
        }
      }
      if (stateChanged || changedEntries.length) {
        // Reenviar solo lo aprendido: así el gossip atraviesa la malla de
        // vecino en vecino sin inundarla con mapas completos.
        const delta = this.gossipPayload({
          entries: changedEntries,
          includeState: stateChanged
        });
        this.schedule(5, () => this.sendToNeighbors(delta, fromDirection));
      }
      return stateChanged || changedEntries.length > 0;
    }

    handleMessage(envelope) {
      const { direction, payload } = envelope;
      if (!payload || !payload.kind) return;
      if (this.isModule) {
        // Relevo físico sin estado de pantalla: pasa gossip y
        // mensajes de aplicación, pero no hola/coordenadas (un
        // píxel tras un módulo no debe heredar una celda falsa).
        if (this.powered && (payload.kind === 'gossip' || payload.kind === 'app-message')) {
          this.sendToNeighbors(payload, direction);
        }
        return;
      }
      if (payload.kind === 'hola') {
        this.handleHello(direction, payload.node);
      } else if (payload.kind === 'coordenadas') {
        const delta = DIRECTIONS[DIRECTIONS[direction].opposite];
        const derived = {
          x: payload.senderCoord.x + delta.dx,
          y: payload.senderCoord.y + delta.dy
        };
        if (this.betterOrigin(payload.originRank, payload.originId) ||
            (payload.originId === this.originId && payload.epoch >= this.coordEpoch)) {
          this.adoptCoord(derived, payload.originId, payload.originRank, payload.epoch, direction);
        }
      } else if (payload.kind === 'gossip') {
        this.mergeGossip(payload, direction);
      } else if (payload.kind === 'app-message') {
        if (this.externalOrder) {
        const order = this.externalOrder;
        const light = framework.createLight(this.now);
        if (order.type === 'off') this.light = light.off();
        else if (order.type === 'light') this.light = light.color(order.color, { brightness: order.brightness });
        else if (order.type === 'pattern') this.light = light.preset(order.name, this.externalSince);
        else if (order.type === 'blink') {
          const phase = Math.floor((this.now - this.externalSince + (order.phase_ms || 0)) / Math.max(1, order.period_ms || 900));
          this.light = phase % 2 === 0 ? light.color(order.color) : light.off();
        } else if (order.type === 'breathe') {
          const cycle = Math.max(1, order.period_ms || 2400);
          const t = ((this.now - this.externalSince) % cycle) / cycle;
          const brightness = 0.15 + 0.8 * (0.5 - 0.5 * Math.cos(t * Math.PI * 2));
          this.light = light.color(order.color, { brightness });
        } else this.light = light.off();
        return this.light;
      }
      const definition = appDefinitions[this.app.id];
        if (definition && definition.onMessage) {
          definition.onMessage(this.createContext(), { ...payload.message, from: direction });
        }
      }
    }

    bounds() {
      const entries = Array.from(this.knownNodes.values())
        .filter((e) => e.coord && isScreenType(e.type));
      if (!entries.length || !this.coord) return null;
      const xs = entries.map((e) => e.coord.x);
      const ys = entries.map((e) => e.coord.y);
      return {
        minX: Math.min(...xs), maxX: Math.max(...xs),
        minY: Math.min(...ys), maxY: Math.max(...ys),
        width: Math.max(...xs) - Math.min(...xs) + 1,
        height: Math.max(...ys) - Math.min(...ys) + 1,
        count: entries.length
      };
    }

    setExternalOrder(order) {
      if (this.isModule) return;
      this.externalOrder = order ? clone(order) : null;
      this.externalSince = this.now;
      this.updateLight();
    }

    updateLight() {
      if (this.isModule) {
        this.light = { on: false, color: '#1f2937', brightness: 0 };
        return this.light;
      }
      if (!this.powered) {
        this.light = { on: false, color: '#030712', brightness: 0 };
        return this.light;
      }
      if (this.externalOrder) {
        const order = this.externalOrder;
        const light = framework.createLight(this.now);
        if (order.type === 'off') this.light = light.off();
        else if (order.type === 'light') this.light = light.color(order.color, { brightness: order.brightness });
        else if (order.type === 'pattern') this.light = light.preset(order.name, this.externalSince);
        else if (order.type === 'blink') {
          const phase = Math.floor((this.now - this.externalSince + (order.phase_ms || 0)) / Math.max(1, order.period_ms || 900));
          this.light = phase % 2 === 0 ? light.color(order.color) : light.off();
        } else if (order.type === 'breathe') {
          const cycle = Math.max(1, order.period_ms || 2400);
          const t = ((this.now - this.externalSince) % cycle) / cycle;
          const brightness = 0.15 + 0.8 * (0.5 - 0.5 * Math.cos(t * Math.PI * 2));
          this.light = light.color(order.color, { brightness });
        } else this.light = light.off();
        return this.light;
      }
      const definition = appDefinitions[this.app.id];
      if (definition && definition.render) {
        this.light = definition.render(this.createContext());
        return this.light;
      }
      let on = false;
      let color = '#111827';
      if (this.app.id === 'letras') {
        on = this.letterPixelOn();
        color = '#4ade80';
      }
      this.light = { on, color: on ? color : '#111827', brightness: on ? 1 : 0.08 };
      return this.light;
    }

    letterPixelOn() {
      const bounds = this.bounds();
      if (!bounds || !this.coord) return false;
      const localX = this.coord.x - bounds.minX;
      const localY = this.coord.y - bounds.minY;
      const row = localY - Math.floor((bounds.height - 5) / 2);
      if (row < 0 || row > 4) return false;
      const raw = String(this.shared.texto.value || 'HOLA').toUpperCase()
        .normalize('NFD').replace(/[\u0300-\u036f]/g, '');
      const text = (raw || 'HOLA') + '   ';
      const scroll = Math.floor(this.now / 220);
      const column = localX + scroll;
      const charIndex = Math.floor(column / 4) % text.length;
      const glyphColumn = column % 4;
      if (glyphColumn === 3) return false;
      const glyph = FONT_3X5[text[charIndex]] || FONT_3X5['?'];
      return glyph[row][glyphColumn] === '1';
    }

    tick(now) {
      this.now = now;
      if (!this.powered) {
        this.inbox = [];
        this.updateLight();
        return;
      }
      const due = this.inbox.splice(0, this.inbox.length);
      for (const envelope of due) this.handleMessage(envelope);
      if (this.isModule) {
        this.updateLight();
        return;
      }

      const ready = [];
      this.timers = this.timers.filter((timer) => {
        if (timer.at <= now) { ready.push(timer); return false; }
        return true;
      });
      ready.sort((a, b) => a.at - b.at || a.seq - b.seq);
      for (const timer of ready) timer.fn();

      if (now >= this.nextHeartbeatAt) {
        this.nextHeartbeatAt = now + 400;
        this.heartbeatSeq += 1;
        this._rememberSelf(true);
        if (this.neighbors().length) this.sendToNeighbors(this.gossipPayload());
      }

      // Olvidar nodos cuyo latido ya no llega (retirados o en otra componente).
      for (const [id, entry] of this.knownNodes) {
        if (id !== this.id && now - entry.originatedAt > 1800) this.knownNodes.delete(id);
      }
      this.updateLight();
    }

    snapshot() {
      return {
        id: this.id,
        type: this.type,
        typeLabel: TYPE_LABEL[this.type],
        isModule: this.isModule,
        powered: this.powered,
        coord: clone(this.coord),
        originId: this.originId,
        app: clone(this.app),
        shared: clone(this.shared),
        neighbors: this.neighbors(),
        knownCount: this.knownNodes.size,
        bounds: this.bounds(),
        light: clone(this.light),
        messageCount: this.messageCount
      };
    }
  }

  class Mesh {
    constructor({ messageDelayMs = 30, benchPower = false, onLog } = {}) {
      this.benchPower = benchPower; // Alimentación de laboratorio en los maestros
      this.nodes = new Map();       // id -> PixelNode (mundo físico)
      this.positions = new Map();   // id -> {x,y} solo para colocar/enlazar
      this.grid = new Map();        // "x,y" -> id solo para colocar/enlazar
      this.queue = [];              // mensajes en tránsito entre aristas
      this.now = 0;
      this.seq = 0;
      this.messageDelayMs = messageDelayMs;
      this.messagesSent = 0;
      this.onLog = onLog || function () {};
      this.appVersion = 0;
    }

    log(message) { this.onLog(message); }
    key(x, y) { return `${x},${y}`; }
    nodeAt(x, y) {
      const id = this.grid.get(this.key(x, y));
      return id ? this.nodes.get(id) : null;
    }
    positionOf(id) { return clone(this.positions.get(id)); }

    updatePower() {
      const visited = new Set();
      for (const start of this.nodes.values()) {
        if (visited.has(start.id)) continue;
        const component = [];
        const stack = [start];
        visited.add(start.id);
        while (stack.length) {
          const node = stack.pop();
          component.push(node);
          const pos = this.positions.get(node.id);
          for (const direction of DIRECTION_NAMES) {
            const delta = DIRECTIONS[direction];
            const neighbor = this.nodeAt(pos.x + delta.dx, pos.y + delta.dy);
            if (neighbor && !visited.has(neighbor.id)) {
              visited.add(neighbor.id);
              stack.push(neighbor);
            }
          }
        }
        const powered = component.some((node) => POWER_SOURCE_TYPES.has(node.type) ||
          (this.benchPower && node.type === 'maestro'));
        for (const node of component) node.setPowered(powered);
      }
      this.queue = this.queue.filter((message) => {
        const from = this.nodes.get(message.fromId);
        const to = this.nodes.get(message.toId);
        return from && to && from.powered && to.powered;
      });
    }

    addPixel(x, y, type = 'esclavo', id) {
      if (this.nodeAt(x, y)) return null;
      const nodeId = id || `P${++this.seq}`;
      if (this.nodes.has(nodeId)) throw new Error(`Identificador duplicado: ${nodeId}`);
      const node = new PixelNode({
        id: nodeId,
        type,
        log: (m) => this.log(m),
        transport: (fromNode, direction, payload) => this.transport(fromNode, direction, payload)
      });
      node.now = this.now;
      node.nextHeartbeatAt = this.now + 400;
      this.nodes.set(nodeId, node);
      this.positions.set(nodeId, { x, y });
      this.grid.set(this.key(x, y), nodeId);
      this.updatePower();
      // Enlazar aristas con vecinos físicos y avisar a ambos extremos.
      for (const direction of DIRECTION_NAMES) {
        const delta = DIRECTIONS[direction];
        const neighbor = this.nodeAt(x + delta.dx, y + delta.dy);
        if (neighbor) {
          neighbor.onNeighborConnected(delta.opposite);
          node.onNeighborConnected(direction);
        }
      }
      node.tick(this.now);
      return node;
    }

    removePixel(x, y) {
      const node = this.nodeAt(x, y);
      if (!node) return null;
      for (const direction of DIRECTION_NAMES) {
        const delta = DIRECTIONS[direction];
        const neighbor = this.nodeAt(x + delta.dx, y + delta.dy);
        if (neighbor) neighbor.onNeighborDisconnected(delta.opposite);
      }
      this.grid.delete(this.key(x, y));
      this.positions.delete(node.id);
      this.nodes.delete(node.id);
      this.queue = this.queue.filter((m) => m.fromId !== node.id && m.toId !== node.id);
      this.updatePower();
      this.log(`${node.id}: píxel retirado de la malla`);
      return node;
    }

    clear() {
      this.nodes.clear();
      this.positions.clear();
      this.grid.clear();
      this.queue = [];
      this.messagesSent = 0;
    }

    transport(fromNode, direction, payload) {
      const pos = this.positions.get(fromNode.id);
      if (!pos) return false;
      const delta = DIRECTIONS[direction];
      const target = this.nodeAt(pos.x + delta.dx, pos.y + delta.dy);
      if (!target || !fromNode.powered || !target.powered) return false;
      this.messagesSent += 1;
      this.queue.push({
        deliverAt: this.now + this.messageDelayMs,
        fromId: fromNode.id,
        toId: target.id,
        direction: delta.opposite, // arista por la que entra en el receptor
        payload
      });
      return true;
    }

    loadApp(appId, texto) {
      this.appVersion += 1;
      const nodes = Array.from(this.nodes.values());
      if (!nodes.length) return 0;
      // La aplicación entra por los maestros alimentados (como si llegara por Wi-Fi
      // o cable) y desde ahí se propaga de vecino en vecino. Sin una fuente
      // de alimentación no hay ningún píxel capaz de recibirla.
      const entryPoints = nodes.filter((n) => n.type === 'maestro' && n.powered);
      for (const node of entryPoints) node.injectApp(appId, this.appVersion, texto);
      return entryPoints.length;
    }

    setText(text) {
      const nodes = Array.from(this.nodes.values());
      const entryPoints = nodes.filter((n) => n.type === 'maestro' && n.powered);
      for (const node of entryPoints) node.setSharedText(text);
    }

    setExternalOrder(id, order) {
      const node = this.nodes.get(id);
      if (node) node.setExternalOrder(order);
      return node;
    }

    clearExternalOrders() {
      for (const node of this.nodes.values()) node.setExternalOrder(null);
    }

    touchAt(x, y) {
      const node = this.nodeAt(x, y);
      if (node) node.touch();
      return node;
    }

    tick(dtMs = 50) {
      const steps = Math.max(1, Math.ceil(dtMs / 10));
      const step = dtMs / steps;
      for (let i = 0; i < steps; i += 1) {
        this.now += step;
        const due = [];
        this.queue = this.queue.filter((message) => {
          if (message.deliverAt <= this.now) { due.push(message); return false; }
          return true;
        });
        for (const message of due) {
          const target = this.nodes.get(message.toId);
          if (target) target.receive({ direction: message.direction, payload: message.payload });
        }
        for (const node of this.nodes.values()) node.tick(this.now);
      }
      return this.now;
    }

    snapshot() {
      return Array.from(this.nodes.values()).map((node) => ({
        ...node.snapshot(),
        position: this.positionOf(node.id)
      }));
    }

    /* Solo píxeles de pantalla alimentados: lo que ve la app. */
    screenPixels() {
      return this.snapshot()
        .filter((node) => !node.isModule && node.powered)
        .map((node) => ({
          id: node.id, x: node.position.x, y: node.position.y, type: node.type
        }));
    }

    /* Módulos de capacidad presentes, fuera de la forma. */
    modules() {
      return this.snapshot()
        .filter((node) => node.isModule)
        .map((node) => ({ id: node.id, type: node.type, powered: node.powered }));
    }
  }

  const api = {
    Mesh, PixelNode, DIRECTIONS, TYPE_LABEL, FONT_3X5,
    isModuleType, isScreenType
  };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.PixelesModel = api;
})(typeof window !== 'undefined' ? window : globalThis);
