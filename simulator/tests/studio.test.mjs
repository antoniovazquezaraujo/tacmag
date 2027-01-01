import test from "node:test";
import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {createHash} from "node:crypto";
import {makeEngine,validateLayout,validateApplication} from "../studio/engine.mjs";
import {examples,template} from "../studio/examples.mjs";
const wasmBinary=await readFile(new URL("../studio/runtime/tacmag-runtime.wasm",import.meta.url));
const engine=await makeEngine({wasmBinary});
const app=(source,id="test-app")=>({id,name:"Prueba",version:"1.0.0",source});
const pixel=(x,y)=>engine.snapshot().cells.find(p=>p.x===x&&p.y===y);
const tap=(p)=>{engine.touch(p.x,p.y,true);engine.step(80);engine.touch(p.x,p.y,false);engine.step(100);};
for(const [id,name,_,n] of examples)test("Lua real: "+id,async()=>{
  const source=await readFile(new URL("../lua/"+id+".lua",import.meta.url),"utf8");
  const bytes=engine.run(template(n),{id,name,version:"1.0.0",source});
  assert.equal(engine.snapshot().discovered,n);
  assert.ok(bytes.length>source.length);
  const p=template(n)[0];tap(p);engine.step(350);
});
test("Toque local y remoto enciende su vecino, sin espejo JS",()=>{
  const c=template(3);
  engine.run(c,app('tacmag.on_touch(function(p) local q=tacmag.pixel_at(p.x+1,p.y); if q then tacmag.light(q,"#00ff88") end end)'));
  tap(c[0]);assert.notEqual(pixel(c[1].x,c[1].y).rgb,0);assert.equal(pixel(c[2].x,c[2].y).rgb,0);
  tap(c[1]);assert.notEqual(pixel(c[2].x,c[2].y).rgb,0);
});
test("Reconfiguración en caliente y recuperación de energía",()=>{
  const c=template(3);
  engine.run(c,app('tacmag.on_shape(function() tacmag.all("#00ff00") end); tacmag.all("#00ff00")'));
  engine.step(100);assert.notEqual(pixel(c[2].x,c[2].y).rgb,0);
  engine.remove(c[1].x,c[1].y);engine.step(7000);
  assert.equal(pixel(c[2].x,c[2].y).rgb,0);assert.equal(engine.snapshot().discovered,1);
  engine.add(c[1].x,c[1].y);engine.step(5000);assert.equal(engine.snapshot().discovered,3);
  assert.notEqual(pixel(c[2].x,c[2].y).rgb,0);
});
test("Paquete v1 contiene el mismo Lua UTF-8 y hash",()=>{
  const source='tacmag.log("¡Hola, Antonio!")';
  const b=Buffer.from(engine.run(template(1),app(source)));
  const boundary=b.indexOf("\n\n"),head=b.subarray(0,boundary).toString(),body=b.subarray(boundary+2);
  assert.match(head,/TACMAG-APP 1/);
  const hash=createHash("sha256").update(body).digest("hex");assert.ok(head.includes(hash));
  const len=Number(head.match(/manifest-length: (\d+)/)[1]);assert.equal(body.subarray(len).toString(),source);
});
test("Límite de instrucciones y sandbox: no hay acceso a OS",()=>{
  assert.throws(()=>engine.run(template(1),app("while true do end")));
  assert.throws(()=>engine.run(template(1),app('os.execute("echo NO")')));
  assert.throws(()=>engine.run(template(1),app("syntax / broken")));
  engine.run(template(1),app('tacmag.log("ok")'));assert.match(engine.snapshot().log,/ok/);
});
test("Contador no duplica el clic doble",async()=>{
  const source=await readFile(new URL("../lua/contador.lua",import.meta.url),"utf8");
  const [p]=template(1);engine.run([p],app(source));tap(p);engine.step(300);
  assert.match(engine.snapshot().log,/Contador: 1\/10/);
  tap(p);tap(p);engine.step(300);assert.match(engine.snapshot().log,/Contador: 0\/10\s*$/);
});
test("Validación de malla y fuente",()=>{
  assert.throws(()=>validateLayout([]));assert.throws(()=>validateLayout([{x:0,y:0,master:true},{x:0,y:0,master:false}]));
  assert.throws(()=>validateApplication(app("\0")));assert.throws(()=>validateApplication({...app("x"),version:"1"}));
});

test("Maestro y esclavos: mismo RGB para el mismo brillo y tras reconectar",()=>{
  const c=template(3);
  for(const br of [0.1,0.3,0.6,1]){
    engine.run(c,app(`tacmag.all("#ffffff", ${br})`));
    engine.step(1000);
    const rgb=engine.snapshot().cells.map(p=>p.rgb);
    const level=Math.round(br*255);
    assert.deepEqual(rgb,[level*0x010101,level*0x010101,level*0x010101]);
  }
  engine.run(c,app('tacmag.on_shape(function() tacmag.all("#ffffff",1) end); tacmag.all("#ffffff",1)'));
  engine.remove(c[1].x,c[1].y);engine.step(7000);
  assert.equal(pixel(c[2].x,c[2].y).rgb,0);
  engine.add(c[1].x,c[1].y);engine.step(5000);
  assert.deepEqual(engine.snapshot().cells.map(p=>p.rgb),[0xffffff,0xffffff,0xffffff]);
});
