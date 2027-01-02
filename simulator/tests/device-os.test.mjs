import test from "node:test";
import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {makeEngine} from "../studio/engine.mjs";
import {rectangle} from "../studio/examples.mjs";
import {createCatalog,CAPACITY,allocation,readPackage,STORE_KEY} from "../studio/device-catalog.mjs";
import {createGestures,meshGeometry,GESTURES} from "../studio/device-gestures.mjs";
const wasmBinary=await readFile(new URL("../studio/runtime/tacmag-runtime.wasm",import.meta.url));
const engine=await makeEngine({wasmBinary});
const storage=()=>{const map=new Map();return {getItem:k=>map.get(k)??null,setItem:(k,v)=>map.set(k,v)}};
const pkg=(id,source='tacmag.log("ok")',version="1.0.0")=>engine.run(rectangle(1,1),{id,name:id,version,source:source});
test("Catálogo flexible: ocho paquetes exactos, persistencia, selección, actualización, eliminación",async()=>{
  const mem=storage(),cat=createCatalog(mem);await cat.load();
  const inputs=[];
  for(let i=0;i<8;i++){const bytes=pkg("app-"+i);inputs.push(bytes);await cat.install(bytes);}
  assert.equal(cat.snapshot().entries.length,8);assert.equal(cat.snapshot().used,8*4096);
  cat.select("app-5");const reopened=createCatalog(mem);await reopened.load();
  assert.equal(reopened.snapshot().selected,"app-5");assert.deepEqual((await reopened.get("app-5")).bytes,inputs[5]);
  await assert.rejects(reopened.install(pkg("app-5")));
  const replacement=pkg("app-5",'tacmag.log("new")',"1.0.1");
  await reopened.install(replacement,{replace:true});
  assert.deepEqual((await reopened.get("app-5")).bytes,replacement);
  reopened.remove("app-5");assert.equal(reopened.snapshot().selected,null);assert.equal(reopened.snapshot().entries.length,7);
});
test("Catálogo: rechaza paquete corrupto y una actualización sin espacio, conserva anterior",async()=>{
  const mem=storage(),cat=createCatalog(mem);await cat.load();
  let original=pkg("app");
  await cat.install(original);const corrupt=original.slice();corrupt[corrupt.length-1]^=1;
  await assert.rejects(cat.install(corrupt,{replace:true}));
  // Aproximadamente 64 KiB Lua por cada paquete, 17 sectores; tres llenan 204 KiB.
  const large="--"+ "x".repeat(65510)+"\ntacmag.log('ok')";
  await cat.install(pkg("big1",large));await cat.install(pkg("big2",large));
  await assert.rejects(cat.install(pkg("big3",large)),/sectores/);
  assert.deepEqual((await cat.get("app")).bytes,original);assert.equal(cat.snapshot().entries.length,3);
  assert.ok(cat.snapshot().used<=CAPACITY);assert.equal(allocation(4097),8192);
  const old=mem.getItem(STORE_KEY);
  mem.setItem=()=>{throw Error("cuota");};
  await assert.rejects(cat.install(pkg("app",'tacmag.log("otro")'),{replace:true}));
  assert.equal(mem.getItem(STORE_KEY),old);assert.deepEqual((await cat.get("app")).bytes,original);
});
test("Paquete instalado y reejecutado por el motor C/Lua coincide byte a byte",async()=>{
  const source=await readFile(new URL("../lua/contador.lua",import.meta.url),"utf8");
  const original=pkg("contador",source);
  const p=await readPackage(original);
  assert.deepEqual(engine.run(rectangle(1,1),p.app),original);
  engine.touch(3,3,true);engine.step(80);engine.touch(3,3,false);engine.step(400);
  assert.match(engine.snapshot().log,/Contador: 1\/10/);
});
function harness(w,h,mode="menu"){
  const cells=rectangle(w,h),geometry=meshGeometry(cells),events=[];
  const gestures=createGestures({geometry,getMode:()=>mode,emit:e=>events.push(e)});
  const master=geometry.master,at=(x,y)=>cells.find(p=>p.x===geometry.minX+x&&p.y===geometry.minY+y);
  const tap=(p,t)=>{gestures.press("p",p,t);gestures.release("p",t+80);};
  return {gestures,master,at,events,set mode(m){mode=m;},tap};
}
test("Un píxel: click, doble, triple y larga son mutuamente excluyentes",()=>{
  const h=harness(1,1,"menu");h.tap(h.master,0);h.gestures.advance(340);assert.deepEqual(h.events.map(e=>e.type),["next"]);
  h.events.length=0;h.tap(h.master,500);h.tap(h.master,650);h.gestures.advance(1000);assert.deepEqual(h.events.map(e=>e.type),["enter"]);
  h.events.length=0;h.mode="app";h.tap(h.master,1100);h.tap(h.master,1250);h.tap(h.master,1400);
  assert.deepEqual(h.events.map(e=>e.type),["back"]);
  h.events.length=0;h.gestures.press("p",h.master,1700);h.gestures.advance(1700+GESTURES.powerHold);h.gestures.release("p",3100);assert.deepEqual(h.events.map(e=>e.type),["power"]);
});
test("Un píxel: clic y doble clic se entregan completos conservando el intervalo",()=>{
  const h=harness(1,1,"app");h.tap(h.master,0);h.tap(h.master,150);h.gestures.advance(500);
  assert.equal(h.events.length,1);assert.equal(h.events[0].type,"app-replay");
  assert.deepEqual(h.events[0].taps,[{start:0,duration:80},{start:150,duration:80}]);
  h.events.length=0;h.gestures.press("p",h.master,550);h.gestures.cancel("p");h.gestures.advance(3000);assert.equal(h.events.length,0);
});
test("Malla: izquierda, derecha, centro; ambos extremos reservados incluso dentro de app",()=>{
  const h=harness(7,5);h.tap(h.at(0,2),0);h.tap(h.at(6,2),200);h.tap(h.at(3,2),400);
  assert.deepEqual(h.events.map(e=>e.type),["previous","next","enter"]);
  h.events.length=0;h.mode="app";h.gestures.press("L",h.at(0,4),600);h.gestures.press("R",h.at(6,4),680);
  h.gestures.advance(1080);h.gestures.release("L",1100);h.gestures.release("R",1120);
  assert.deepEqual(h.events.map(e=>e.type),["back"]);
  h.events.length=0;h.tap(h.at(0,4),1200);assert.deepEqual(h.events.map(e=>e.type),["app-replay"]);
  h.events.length=0;h.gestures.press("c",h.at(3,2),1500);h.gestures.release("c",1600);
  assert.deepEqual(h.events.map(e=>[e.type,e.down]),[["app-touch",true],["app-touch",false]]);
});
test("Malla: chord abortado no produce Back ni toques perdidos",()=>{
  const h=harness(7,5,"app");h.gestures.press("L",h.at(0,4),0);h.gestures.press("R",h.at(6,4),60);
  h.gestures.release("L",160);h.gestures.release("R",180);
  assert.ok(!h.events.some(e=>e.type==="back"));assert.deepEqual(h.events.map(e=>e.type),["app-replay","app-touch","app-touch"]);
});
test("Dos columnas: menú de respaldo solo en el maestro",()=>{
  const h=harness(2,2);h.tap(h.at(1,1),0);h.gestures.advance(400);assert.equal(h.events.length,0);
  h.tap(h.master,500);h.gestures.advance(900);assert.equal(h.events[0].type,"next");
});
test("Arrastrar sobre la malla mantiene el solapamiento táctil de Lua",()=>{
  const h=harness(7,5,"app"),a=h.at(3,2),b=h.at(2,2);
  h.gestures.press("p",a,0);h.gestures.move("p",b,80);h.gestures.release("p",160);
  assert.deepEqual(h.events.map(e=>[e.p.x,e.down]),[[a.x,true],[b.x,true],[a.x,false],[b.x,false]]);
});

test("Menú adaptativo: color fijo, iconos estáticos y marquesina sin mover las barras",async()=>{
  const {makeMenuFrame,menuBarColor,MENU_DARK,COLUMN_MS}=await import("../studio/device-menu.mjs");
  const snake={id:"snake",name:"Snake",color:"#22c55e"};
  const lamp={id:"intellilamp",name:"IntelliLamp",color:"#f59e0b"};
  const one=rectangle(1,1),g1=meshGeometry(one);
  const s1=makeMenuFrame(one,g1,snake,0);
  assert.equal(s1.kind,"color");assert.deepEqual([...s1.frame.values()],[snake.color]);
  assert.deepEqual(makeMenuFrame(one,g1,snake,4000).frame,s1.frame);
  const tiny=rectangle(3,3),gt=meshGeometry(tiny);
  assert.ok([...makeMenuFrame(tiny,gt,snake).frame.values()].includes(snake.color));
  const small=rectangle(5,3),gs=meshGeometry(small),is=makeMenuFrame(small,gs,snake);
  assert.equal(is.kind,"icon");assert.deepEqual(makeMenuFrame(small,gs,snake,500).frame,is.frame);
  const il=makeMenuFrame(small,gs,lamp);
  assert.notDeepEqual([...il.frame.values()].map(v=>v===MENU_DARK),[...is.frame.values()].map(v=>v===MENU_DARK));
  const large=rectangle(7,5),gl=meshGeometry(large),f1=makeMenuFrame(large,gl,snake,0),f2=makeMenuFrame(large,gl,snake,COLUMN_MS);
  assert.equal(f1.kind,"text");assert.notDeepEqual(f1.frame,f2.frame);
  for(const p of large.filter(p=>gl.region(p)!=="center")){
    const k=p.x+","+p.y,gray=menuBarColor(p.y,gl.minY,gl.maxY);assert.equal(f1.frame.get(k),gray);assert.equal(f2.frame.get(k),gray);
  }
  assert.equal(menuBarColor(gl.minY,gl.minY,gl.maxY),"#606060");
  assert.equal(menuBarColor(gl.maxY,gl.minY,gl.maxY),"#2c2c2c");
  assert.equal(menuBarColor(0,0,0),"#464646");
  const narrow=rectangle(7,4);assert.equal(makeMenuFrame(narrow,meshGeometry(narrow),snake).kind,"icon");
  const hole=large.filter(p=>p.x!==gl.minX+2||p.y!==gl.minY+2);
  assert.equal(makeMenuFrame(hole,meshGeometry(hole),snake).kind,"icon");
});
