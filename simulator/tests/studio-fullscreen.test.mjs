import test from "node:test";
import assert from "node:assert/strict";
import {fitBoard} from "../studio/fullscreen.mjs";
test("Pantalla completa ajusta la malla, sin deformar las celdas",()=>{
  assert.equal(fitBoard(1000,600,8,5),951);
  assert.equal(fitBoard(390,700,7,5),390);
  assert.equal(fitBoard(650,300,1,1),300);
  assert.ok(fitBoard(700,300,8,8)<=300);
  assert.ok(fitBoard(300,700,8,1)<=300);
});
