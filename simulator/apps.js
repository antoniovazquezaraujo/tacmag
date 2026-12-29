/*
 * Aplicaciones TacMag escritas con la API v0.
 * El modelo del simulador las ejecuta nodo a nodo mediante ctx.
 */
(function (global) {
  'use strict';

  const framework = typeof module !== 'undefined' && module.exports
    ? require('./framework.js')
    : global.TacMagFramework;
  const { defineApp } = framework;

  function emptyGame(appVersion) {
    return {
      appVersion,
      tablero: Array(9).fill(''),
      turno: 'X',
      ganador: '',
      lineaGanadora: []
    };
  }

  function winner(tablero) {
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

  const apps = {};

  apps['un-pixel'] = defineApp({
    id: 'un-pixel',
    name: 'IntelliLamp',
    setup(ctx) {
      ctx.state.mode = 0;
      ctx.state.since = ctx.time.nowMs;
    },
    onTouch(ctx) {
      const names = ['apagado', 'luz fija', 'respiración', 'señal SOS', 'semáforo'];
      ctx.state.mode = (ctx.state.mode + 1) % names.length;
      ctx.state.since = ctx.time.nowMs;
      ctx.log(`modo de un píxel: ${names[ctx.state.mode]}`);
    },
    render(ctx) {
      const modes = ['off', 'warm', 'breathe', 'sos', 'traffic'];
      return ctx.light.preset(modes[ctx.state.mode || 0], ctx.state.since);
    }
  });

  apps.intermitente = defineApp({
    id: 'intermitente',
    name: 'Intermitente',
    setup(ctx) {
      ctx.shared.setDefault('activo', true);
    },
    onTouch(ctx) {
      ctx.shared.update('activo', (value) => !value);
    },
    render(ctx) {
      if (!ctx.shared.get('activo')) return ctx.light.off();
      const phase = Math.floor(ctx.time.nowMs / 450) % 2;
      const parity = Math.abs(ctx.pos.x + ctx.pos.y) % 2;
      return parity === phase ? ctx.light.color('#f59e0b') : ctx.light.off();
    }
  });

  apps.onda = defineApp({
    id: 'onda',
    name: 'Onda táctil',
    setup(ctx) {
      ctx.state.litUntil = 0;
    },
    onTouch(ctx) {
      ctx.state.litUntil = ctx.time.nowMs + 320;
      ctx.send.neighbors({ type: 'onda', id: ctx.messageId() }, { delayMs: 90 });
    },
    onMessage(ctx, message) {
      if (message.type !== 'onda' || ctx.seen(message.id)) return;
      ctx.state.litUntil = ctx.time.nowMs + 320;
      ctx.send.neighbors(message, { except: message.from, delayMs: 90 });
    },
    render(ctx) {
      return ctx.time.nowMs < (ctx.state.litUntil || 0)
        ? ctx.light.color('#22d3ee')
        : ctx.light.off();
    }
  });

  apps['tres-en-raya'] = defineApp({
    id: 'tres-en-raya',
    name: 'Tres en raya',
    requires: { minWidth: 3, minHeight: 3 },
    setup(ctx) {
      ctx.shared.setDefault('partida', emptyGame(ctx.app.version));
    },
    onTouch(ctx) {
      const game = JSON.parse(JSON.stringify(ctx.shared.get('partida')));
      if (game.ganador) {
        ctx.shared.set('partida', emptyGame(ctx.app.version));
        ctx.log('nueva partida de tres en raya');
        return;
      }
      const index = ctx.select.region({ x: 0, y: 0, width: 3, height: 3 }).indexOfSelf();
      if (index < 0) {
        ctx.log('fuera del tablero 3×3 o forma aún no aprendida');
        return;
      }
      if (game.tablero[index]) {
        ctx.log(`casilla ocupada por ${game.tablero[index]}`);
        return;
      }
      game.tablero[index] = game.turno;
      const result = winner(game.tablero);
      game.ganador = result.ganador;
      game.lineaGanadora = result.lineaGanadora;
      if (!game.ganador) game.turno = game.turno === 'X' ? 'O' : 'X';
      ctx.shared.set('partida', game);
      ctx.log(game.ganador
        ? `fin de la partida (${game.ganador})`
        : `juega ${game.tablero[index]}; turno de ${game.turno}`);
    },
    render(ctx) {
      const index = ctx.select.region({ x: 0, y: 0, width: 3, height: 3 }).indexOfSelf();
      if (index < 0) return ctx.light.off();
      const game = ctx.shared.get('partida');
      const mark = game.tablero[index];
      const winning = game.lineaGanadora.includes(index);
      const blink = Math.floor(ctx.time.nowMs / 350) % 2 === 0;
      if (winning && !blink) return ctx.light.off();
      if (mark === 'X') return ctx.light.color('#22d3ee');
      if (mark === 'O') return ctx.light.color('#f472b6');
      return ctx.light.color('#334155', { brightness: 0.25 });
    }
  });

  const api = { apps, emptyGame };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.TacMagApps = api;
})(typeof window !== 'undefined' ? window : globalThis);
