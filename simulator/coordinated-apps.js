'use strict';

/*
 * Aplicaciones coordinadas de ejemplo.
 * En el producto real esta lógica vivirá en Lua en el maestro; aquí se
 * escribe en JavaScript contra la misma API `tacmag` para probarla en el
 * simulador sin intérprete Lua todavía.
 */
(function (global) {
  function tresEnRaya(tacmag) {
    let board = Array(9).fill(0);
    let turn = 'X';
    let winner = null;
    const lines = [
      [0, 1, 2], [3, 4, 5], [6, 7, 8],
      [0, 3, 6], [1, 4, 7], [2, 5, 8],
      [0, 4, 8], [2, 4, 6]
    ];

    function checkWinner() {
      for (const line of lines) {
        const a = board[line[0]];
        if (a !== 0 && a === board[line[1]] && a === board[line[2]]) return a;
      }
      return board.every((cell) => cell !== 0) ? 'draw' : null;
    }

    function render() {
      for (const pixel of tacmag.pixels()) {
        const cell = tacmag.region_index(pixel, 0, 0, 3, 3);
        if (cell == null) tacmag.off(pixel);
        else if (board[cell] === 'X') tacmag.light(pixel, '#22d3ee');
        else if (board[cell] === 'O') tacmag.light(pixel, '#f472b6');
        else tacmag.light(pixel, '#334155', 0.25);
      }
    }

    tacmag.on_touch((pixel) => {
      if (winner != null) {
        board = Array(9).fill(0);
        turn = 'X';
        winner = null;
        render();
        return;
      }
      const cell = tacmag.region_index(pixel, 0, 0, 3, 3);
      if (cell == null || board[cell] !== 0) return;
      board[cell] = turn;
      winner = checkWinner();
      if (winner == null) turn = turn === 'X' ? 'O' : 'X';
      render();
    });
    tacmag.on_shape(render);
    render();

    return {
      state() {
        return { board: [...board], turn, winner };
      }
    };
  }

  function intelliLamp(tacmag) {
    const modes = ['off', 'warm', 'breathe', 'sos', 'traffic'];
    let mode = 0;
    function render() {
      const pixel = tacmag.pixels()[0];
      if (pixel) tacmag.pattern(pixel, modes[mode]);
    }
    tacmag.on_touch(() => {
      mode = (mode + 1) % modes.length;
      render();
    });
    tacmag.on_shape(render);
    render();
    return { state: () => ({ mode: modes[mode] }) };
  }

  function letras(tacmag, initialText) {
    let text = initialText || 'HOLA';
    let offset = 0;
    function render() { tacmag.text(text, offset, '#4ade80'); }
    tacmag.every(220, () => { offset += 1; render(); });
    tacmag.on_shape(render);
    render();
    return {
      setText(nextText) { text = nextText || 'HOLA'; offset = 0; render(); },
      state: () => ({ text, offset })
    };
  }

  const api = { tresEnRaya, intelliLamp, letras };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.TacMagCoordinatedApps = api;
})(typeof window !== 'undefined' ? window : globalThis);
