// Ejemplos de la API pública propuesta en docs/historia/api-v0.md.
// Todavía no los ejecuta el simulador: sirven como contrato de diseño.

export const intelliLamp = defineApp({
  id: 'intellilamp',
  name: 'IntelliLamp',
  version: '0.1.0',
  setup(ctx) {
    ctx.state.mode = 0;
  },
  onTouch(ctx) {
    ctx.state.mode = (ctx.state.mode + 1) % 5;
  },
  render(ctx) {
    const modes = ['off', 'warm', 'breathe', 'sos', 'traffic'];
    return ctx.light.preset(modes[ctx.state.mode]);
  }
});

export const intermitente = defineApp({
  id: 'intermitente',
  name: 'Intermitente',
  version: '0.1.0',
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

export const ondaTactil = defineApp({
  id: 'onda',
  name: 'Onda táctil',
  version: '0.1.0',
  setup(ctx) {
    ctx.state.litUntil = 0;
  },
  onTouch(ctx) {
    ctx.state.litUntil = ctx.time.nowMs + 320;
    ctx.send.neighbors({ type: 'onda', id: ctx.messageId() });
  },
  onMessage(ctx, message) {
    if (message.type !== 'onda' || ctx.seen(message.id)) return;
    ctx.state.litUntil = ctx.time.nowMs + 320;
    ctx.send.neighbors(message, { except: message.from });
  },
  render(ctx) {
    return ctx.time.nowMs < ctx.state.litUntil
      ? ctx.light.color('#22d3ee')
      : ctx.light.off();
  }
});
