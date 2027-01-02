import test from "node:test";
import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {createHash} from "node:crypto";
import {makeEngine,validateLayout,validateApplication} from "../studio/engine.mjs";
import {examples,template,rectangle} from "../studio/examples.mjs";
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

test("Snake: destellos y cuatro controles fijos, crece, gira y reinicia tras chocar",async()=>{
  const source=await readFile(new URL("../lua/snake.lua",import.meta.url),"utf8");
  const c=template(35),x0=c[0].x,y0=c[0].y;
  const at=(x,y)=>pixel(x+x0,y+y0).rgb;
  const touch=(x,y)=>tap({x:x+x0,y:y+y0});
  const keys=[[0,4],[1,4],[6,3],[6,4]];
  engine.run(c,app(source,"snake"));
  // Las teclas alternan durante la presentación y después quedan tenues.
  const seen=new Set();
  for(let i=0;i<20;i++){engine.step(100); for(const [x,y] of keys)seen.add(at(x,y));}
  assert.ok(seen.has(0x4ebfff)&&seen.has(0x15344a));
  assert.ok(keys.every(([x,y])=>at(x,y)===0x15344a));
  assert.equal(at(3,2),0xa3ff75);
  assert.equal(at(2,2),0x22c55e);
  assert.equal(at(4,2),0xff6633);
  touch(4,2);engine.step(900); // tocar la comida no es un control
  assert.equal(at(3,2),0xa3ff75);
  assert.equal(at(4,2),0xff6633);
  touch(1,4);engine.step(800); // derecha
  assert.equal(at(4,2),0xa3ff75);
  assert.equal(at(3,2),0x22c55e);
  assert.equal(at(2,2),0x22c55e);
  assert.match(engine.snapshot().log,/Snake: puntos 1/);
  touch(0,4); // no invertir
  touch(6,3); // arriba
  touch(6,4); // no segundo giro en el mismo paso
  engine.step(650);
  assert.equal(at(4,1),0xa3ff75);
  assert.ok(keys.every(([x,y])=>at(x,y)===0x15344a));
  engine.step(3000);
  assert.ok(engine.snapshot().cells.every(p=>p.rgb===0xa02020));
  assert.match(engine.snapshot().log,/Snake: fin/);
  touch(1,4);engine.step(1800);
  assert.equal(at(3,2),0xa3ff75);
  assert.equal(at(4,2),0xff6633);
  assert.ok(keys.every(([x,y])=>at(x,y)===0x15344a));
});
test("Snake: no juega en malla incompleta y se reinicia al restaurarla",async()=>{
  const source=await readFile(new URL("../lua/snake.lua",import.meta.url),"utf8");
  const c=template(9);
  engine.run(c,app(source,"snake"));
  const p=c[8];engine.remove(p.x,p.y);engine.step(8000);
  assert.match(engine.snapshot().log,/monta un rectángulo/);
  engine.add(p.x,p.y);engine.step(5000);
  assert.equal(engine.snapshot().cells.filter(p=>p.rgb===0xa3ff75).length,1);
  assert.equal(engine.snapshot().cells.filter(p=>p.rgb===0xff6633).length,1);
});
test("Snake: abajo e izquierda son teclas independientes y las teclas no son campo",async()=>{
  const source=await readFile(new URL("../lua/snake.lua",import.meta.url),"utf8");
  const c=template(35),x0=c[0].x,y0=c[0].y;
  const at=(x,y)=>pixel(x+x0,y+y0).rgb;
  const turn=(x,y)=>{tap({x:x+x0,y:y+y0});engine.step(800);};
  engine.run(c,app(source,"snake"));engine.step(2000);
  turn(6,4);assert.equal(at(3,3),0xa3ff75); // abajo
  turn(0,4);assert.equal(at(2,3),0xa3ff75); // izquierda
  turn(6,4);assert.equal(at(2,4),0xa3ff75); // última fila, entre teclas
  turn(0,4);engine.step(1200); // choque con tecla reservada (1,4)
  assert.ok(engine.snapshot().cells.every(p=>p.rgb===0xa02020));
});



test("Letras: 40 píxeles, fotogramas completos cada ~200 ms y dos ciclos",async()=>{
  const source=await readFile(new URL("../lua/letras.lua",import.meta.url),"utf8");
  const c=template(40), y0=c[0].y;
  const rows=()=>Array.from({length:5},(_,i)=>engine.snapshot().cells.filter(p=>p.y===y0+i).map(p=>p.rgb?"1":"0").join(""));
  const word=["101001001000010","101010101000101","111010101000111","101010101000101","101001001110101"].map(r=>r+"00000000");
  const expected=Array.from({length:23},(_,i)=>word.map(r=>(r+r).slice(i,i+8)).join("/"));
  engine.run(c,app(source,"letras"));
  // Las dos posiciones negras consecutivas son indistinguibles.
  const sequence=expected.filter((frame,i)=>i===0||frame!==expected[i-1]);
  const seen=[]; let time=100,last="",lastTime=0;
  for(let i=0;i<420&&seen.length<2*sequence.length;i++){
    engine.step(50);time+=50;
    const frame=rows().join("/");
    if(!seen.length && frame!==sequence[0]) continue;
    if(frame===last) continue;
    assert.equal(frame,sequence[seen.length%sequence.length],"fotograma "+seen.length);
    if(lastTime) assert.ok(time-lastTime<=450,"avance no se atasca");
    assert.equal(engine.snapshot().discovered,40);
    seen.push(frame);last=frame;lastTime=time;
  }
  assert.equal(seen.length,2*sequence.length);
  assert.doesNotMatch(engine.snapshot().log,/monta un rectángulo|actualizar firmware/);
});

test("Frame genérico: RGB arbitrario, paleta de cuatro colores, formas",()=>{
  const c=template(9);
  engine.run(c,app(`
    local done=false
    tacmag.every(50,function()
      if done then return end
      local colors={}
      for i,p in ipairs(tacmag.pixels()) do
        colors[p.id]=string.format("#%02x%02x%02x",16+p.x*30,40+p.y*40,90)
      end
      done=tacmag.frame(colors)
    end)
  `));
  engine.step(3000);
  const a=engine.snapshot().cells;
  const x0=Math.min(...a.map(p=>p.x)),y0=Math.min(...a.map(p=>p.y));
  for (const p of a) assert.equal(p.rgb,((16+(p.x-x0)*30)<<16)|((40+(p.y-y0)*40)<<8)|90);
  engine.run(c,app(`
    local done=false
    local pal={"#ff0000","#00ff00","#0000ff","#ffffff"}
    tacmag.every(50,function()
      if done then return end
      local colors={}
      for _,p in ipairs(tacmag.pixels()) do colors[p.id]=pal[1+(p.x+p.y)%4] end
      done=tacmag.frame(colors,0.5)
    end)
  `));
  engine.step(3000);
  const pal=[0x800000,0x008000,0x000080,0x808080];
  for(const p of engine.snapshot().cells) assert.equal(p.rgb,pal[((p.x-x0)+(p.y-y0))%4]);
});

test("Frame genérico: hueco y reconexión conservan IDs, brillo y color",()=>{
  const c=template(9),p=c[8];
  engine.run(c,app(`
    tacmag.every(150,function()
      local colors={}
      for _,p in ipairs(tacmag.pixels()) do colors[p.id]="#ff6600" end
      tacmag.frame(colors,0.5)
    end)
  `));
  engine.step(3000);
  assert.ok(engine.snapshot().cells.every(p=>p.rgb===0x803300));
  engine.remove(p.x,p.y);engine.step(6000);
  assert.equal(engine.snapshot().discovered,8);
  assert.ok(engine.snapshot().cells.every(p=>p.rgb===0x803300));
  engine.add(p.x,p.y);engine.step(6000);
  assert.equal(engine.snapshot().discovered,9);
  assert.ok(engine.snapshot().cells.every(p=>p.rgb===0x803300));
});

test("Invaders táctil: comienza al tocar, se mueve y dispara en dos tamaños",async()=>{
  const source=await readFile(new URL("../lua/invaders.lua",import.meta.url),"utf8");
  for(const n of [12,35]){
    const c=template(n),x0=c[0].x,y0=c[0].y,w=n===12?3:7,h=n===12?4:5,mid=Math.floor(w/2);
    const at=(x,y)=>pixel(x+x0,y+y0).rgb;
    const touch=(x,y)=>tap({x:x+x0,y:y+y0});
    engine.run(c,app(source,"invaders"));
    engine.step(5500);
    assert.equal(at(mid,0),0x16803d,"verde arriba hasta comenzar");
    assert.equal(at(mid,h-1),0x22d3ee);
    for(const x of [0,w-1]){
      assert.equal(at(x,h-1),0x3b82f6,"dirección azul");
      assert.equal(at(x,h-2),0xff8c26,"disparo naranja");
    }
    touch(0,0);engine.step(300);
    touch(mid,h-1);engine.step(100);
    assert.equal(at(mid,0),0x16803d,"el campo y el centro ya no son controles");
    touch(0,h-1);engine.step(300);
    assert.equal(at(mid-1,h-1),0x22d3ee,"izquierda");
    touch(w-1,h-1);engine.step(300);
    assert.equal(at(mid,h-1),0x22d3ee,"derecha");
    for(const x of [0,w-1]){
      assert.equal(at(x,h-1),0,"dirección invisible en partida");
      assert.equal(at(x,h-2),0,"disparo invisible en partida");
    }
    touch(n===12?0:w-1,h-2);engine.step(1000);
    assert.match(engine.snapshot().log,/derribado, puntos 1/);
    engine.step(10000);assert.ok(engine.snapshot().cells.every(p=>p.rgb===0xef4444));
    engine.step(600);touch(mid,h-1);engine.step(1500);
    assert.equal(at(mid,0),0x16803d,"reinicio en espera");
  }
});

test("Invaders: geometría inválida avisada y recuperación al volver a montar",async()=>{
  const source=await readFile(new URL("../lua/invaders.lua",import.meta.url),"utf8");
  const c=template(12),p=c[11];
  engine.run(c,app(source,"invaders"));engine.remove(p.x,p.y);engine.step(5000);
  assert.match(engine.snapshot().log,/rectángulo de al menos 3x4/);
  engine.add(p.x,p.y);engine.step(5000);
  assert.equal(engine.snapshot().cells.filter(p=>p.rgb===0x16803d).length,1);
});

test("Invaders: destello de salida e impacto limitado a la casilla alcanzada",async()=>{
  const source=await readFile(new URL("../lua/invaders.lua",import.meta.url),"utf8");
  const c=template(35),x0=c[0].x,y0=c[0].y;
  const at=(x,y)=>pixel(x+x0,y+y0).rgb;
  engine.run(c,app(source,"invaders"));engine.step(1500);
  engine.touch(x0,y0+3,true);engine.step(80);engine.touch(x0,y0+3,false);
  const seen={muzzle:false,white:false,orange:false,ember:false};
  for(let i=0;i<42;i++){
    engine.step(50);
    seen.muzzle ||= at(3,4)===0xffffff;
    seen.white ||= at(3,0)===0xffffff;
    seen.orange ||= [0xffb300,0xff8c26].includes(at(3,0));
    seen.ember ||= at(3,0)===0x4a0900;
    for(let y=0;y<4;y++)for(let x=0;x<7;x++){
      if(x!==3)assert.equal(at(x,y),0,"ningún vecino participa en la explosión");
    }
    assert.ok([0xffffff,0x22d3ee].includes(at(3,4)),"la nave destella, después recupera su color");
  }
  assert.deepEqual(seen,{muzzle:true,white:true,orange:true,ember:true});
  assert.equal(at(3,0),0);assert.equal(at(3,4),0x22d3ee);
  assert.match(engine.snapshot().log,/derribado, puntos 1/);
});

test("Invaders: el destello sale de la nave desplazada, no del botón de disparo",async()=>{
  const source=await readFile(new URL("../lua/invaders.lua",import.meta.url),"utf8");
  const c=template(35),x0=c[0].x,y0=c[0].y;
  const at=(x,y)=>pixel(x+x0,y+y0).rgb;
  engine.run(c,app(source,"invaders"));engine.step(1500);
  tap({x:x0,y:y0+4});engine.step(300);
  assert.equal(at(2,4),0x22d3ee);
  engine.touch(x0+6,y0+3,true);engine.step(80);engine.touch(x0+6,y0+3,false);
  let flash=false;
  for(let i=0;i<10;i++){
    engine.step(40);
    flash ||= at(2,4)===0xffffff;
    assert.equal(at(6,3),0,"el botón de disparo no destella");
  }
  assert.ok(flash);assert.equal(at(2,4),0x22d3ee);
});


test("Rectángulos personalizados: tamaños de 1 a 8, un maestro y coordenadas válidas",()=>{
  for(let w=1;w<=8;w++)for(let h=1;h<=8;h++){
    const c=rectangle(w,h),xs=c.map(p=>p.x),ys=c.map(p=>p.y);
    assert.equal(c.length,w*h);assert.equal(c.filter(p=>p.master).length,1);
    assert.equal(Math.max(...xs)-Math.min(...xs)+1,w);
    assert.equal(Math.max(...ys)-Math.min(...ys)+1,h);
    assert.equal(new Set(c.map(p=>p.x+","+p.y)).size,w*h);
    assert.ok(c.every(p=>p.x>=0&&p.x<8&&p.y>=0&&p.y<8));
    validateLayout(c);
  }
  for(const [w,h] of [[0,2],[9,4],[1.5,4],[4,NaN],[4,9],["4",4]])assert.throws(()=>rectangle(w,h));
  assert.deepEqual(rectangle(7,5),template(35));
  assert.deepEqual(rectangle(3,3),template(9));
});

test("Rectángulos personalizados ejecutan Lua real con 24 y 64 píxeles",()=>{
  for(const [w,h] of [[6,4],[8,8]]){
    engine.run(rectangle(w,h),app('tacmag.log("rectángulo"); tacmag.all("#00ff88", 1)'));
    engine.step(5000);
    assert.equal(engine.snapshot().discovered,w*h);
    assert.equal(engine.snapshot().cells.length,w*h);
    assert.ok(engine.snapshot().cells.every(p=>p.rgb===0x00ff88));
  }
});

test("Snake 8x8: el descubrimiento conserva los 64 nodos durante una partida",async()=>{
  // Registrar los movimientos para conducir la serpiente por el perímetro
  // sin introducir cambios artificiales en los mensajes de la malla.
  const source=(await readFile(new URL("../lua/snake.lua",import.meta.url),"utf8"))
    .replace("table.insert(body,1,new)",'table.insert(body,1,new);tacmag.log("HEAD "..new.x.." "..new.y.." "..tacmag.now_ms())');
  const c=rectangle(8,8);
  engine.run(c,app(source,"snake"));engine.step(2000);
  const touch=(x,y)=>tap({x,y});
  touch(1,7);
  let dir="right",lastHead="",moves=0;
  for(let i=0;i<1200;i++){
    engine.step(50);
    const s=engine.snapshot();
    assert.equal(s.cells.length,64,"no retiramos ninguna pieza");
    assert.equal(s.discovered,64,"los ACK de enlace mantienen vivos los vecinos");
    assert.doesNotMatch(s.log,/Snake: monta un rectángulo|Snake: fin|Snake: victoria/);
    const h=s.log.trim().split("\n").filter(x=>x.startsWith("HEAD ")).at(-1);
    if(!h||h===lastHead)continue;
    lastHead=h;moves++;
    const [,x,y]=h.split(" ").map(Number);
    if(dir==="right"&&x===6){touch(7,6);dir="up";}
    else if(dir==="up"&&y===0){touch(0,7);dir="left";}
    else if(dir==="left"&&x===0){touch(7,7);dir="down";}
    else if(dir==="down"&&y===5){touch(1,7);dir="right";}
  }
  assert.ok(moves>=50,"la partida realmente sigue avanzando");
  assert.equal(engine.snapshot().discovered,64);
});

test("Mezclador RGB 8x8: el cambio se presenta completo sin barrido por filas",async()=>{
  const source=await readFile(new URL("../lua/mezclador.lua",import.meta.url),"utf8");
  engine.run(rectangle(8,8),app(source,"mezclador"));
  engine.step(4000);
  const match=(base,marked)=>engine.snapshot().cells.every(p=>p.rgb===(p.x===4&&p.y===4?marked:base));
  assert.ok(match(0x3a3a3a,0x696969));
  engine.touch(4,4,true);engine.step(80);
  engine.touch(3,4,true);engine.step(80);
  engine.touch(4,4,false);engine.touch(3,4,false);
  let first=null,complete=null;
  for(let t=0;t<=1000;t+=10){
    engine.step(10);
    if(first===null&&!match(0x3a3a3a,0x696969))first=t;
    if(match(0x4d3a3a,0x736969)){complete=t;break;}
  }
  assert.notEqual(complete,null);
  assert.ok(complete<=400,"la respuesta llega en menos de 400 ms");
  assert.ok(complete-first<=50,"las esquinas y el centro cambian prácticamente juntas");
});
