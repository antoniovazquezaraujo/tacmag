import {makeEngine} from "./engine.mjs?v=presence-01";
import {examples,rectangle,template} from "./examples.mjs?v=presence-01";
import {validateLayout} from "./validation.mjs";
import {createCatalog,allocation} from "./device-catalog.mjs?v=os-01";
import {makeMenuFrame} from "./device-menu.mjs?v=menu-04";
import {meshGeometry,createGestures} from "./device-gestures.mjs?v=os-01";
import {setupFullscreen} from "./fullscreen.mjs?v=fullscreen-02";
const $=id=>document.getElementById(id);
const catalog=createCatalog(localStorage);
const DEVICE_LAYOUT="tacmag-device-layout-v1";
const getEngine=()=>makeEngine({locateFile:file=>new URL("./runtime/"+file+"?v=presence-01",import.meta.url).href});
const starter=["intellilamp","contador","forma-viva","mezclador","snake","invaders"];
const minimum={snake:[3,3],invaders:[3,4],mezclador:[3,3],"tres-en-raya":[3,3],simon:[3,3],dado:[3,3],letras:[3,5],reloj:[3,3],temporizador:[3,3],metronomo:[3,3],"luz-derecha":[2,1]};
let engine,compiler,cells=rectangle(7,5),geometry=meshGeometry(cells),mode="off",selection=0,runningId=null,initialized=false,busy=false;
let gestures,screen=new Map(),fullscreen=null,last=performance.now(),epoch=0;
let timers=new Set(),replayed=new Map(),log="",errorText="";
let menuIdentity=null,menuStarted=0;
const key=p=>p.x+","+p.y;
const colorOf=rgb=>"#"+Math.max(0,rgb||0).toString(16).padStart(6,"0");
const studioLayout=()=>validateLayout(JSON.parse(localStorage.getItem("tacmag-studio-v1")||"null")?.cells||rectangle(7,5));
function contiguous(layout){
  const remaining=new Map(layout.map(p=>[key(p),p])),start=layout.find(p=>p.master),queue=[start];remaining.delete(key(start));
  for(let i=0;i<queue.length;i++)for(const [dx,dy] of [[0,1],[0,-1],[-1,0],[1,0]]){
    const k=(queue[i].x+dx)+","+(queue[i].y+dy),p=remaining.get(k);if(p){remaining.delete(k);queue.push(p);}
  }
  if(remaining.size)throw Error("La malla del dispositivo debe estar conectada al maestro.");
}
function compatible(e){
  const [w,h]=minimum[e.id]||[1,1];
  return geometry.maxX-geometry.minX+1>=w&&geometry.maxY-geometry.minY+1>=h;
}
function menuApps(){return catalog.snapshot().entries.filter(compatible);}
function selected(){const apps=menuApps();return apps[((selection%apps.length)+apps.length)%apps.length]||null;}
function restoreSelection(){
  const apps=menuApps(),i=apps.findIndex(e=>e.id===catalog.snapshot().selected);selection=Math.max(i,0);
}
function report(e){errorText=e?.message||String(e||"");$("device-error").hidden=!errorText;$("device-error").textContent=errorText;}
function renderCatalog(){
  const s=catalog.snapshot();$("device-memory").textContent=s.entries.length+" aplicaciones · "+(s.used/1024)+" de "+(s.capacity/1024)+" KiB asignados";
  $("device-space").max=s.capacity;$("device-space").value=s.used;
  const list=$("device-catalog");list.replaceChildren();
  for(const entry of s.entries){
    const row=document.createElement("li"),swatch=document.createElement("span"),detail=document.createElement("div"),name=document.createElement("strong"),small=document.createElement("small"),remove=document.createElement("button");
    swatch.className="swatch";swatch.style.backgroundColor=entry.color;detail.className="app-detail";name.textContent=entry.name;
    small.textContent="v"+entry.version+" · "+entry.size+" B · "+(allocation(entry.size)/1024)+" KiB de flash"+(compatible(entry)?"":" · requiere otra malla");
    remove.textContent="Quitar";remove.disabled=mode==="app"||busy;remove.onclick=async()=>{if(mode==="app"||busy)return;if(!confirm("¿Eliminar "+entry.name+" del dispositivo virtual?"))return;try{await catalog.load();catalog.remove(entry.id);restoreSelection();render();renderCatalog();}catch(e){report(e);}};
    detail.append(name,small);row.append(swatch,detail,remove);list.append(row);
  }
  $("device-install").disabled=busy||mode==="app"||!initialized;
  for(const id of ["device-one","device-seven","device-studio-layout","device-width","device-height"])$(id).disabled=busy||!initialized;
  $("device-rectangle").querySelector("button").disabled=busy||!initialized;
}
function clearTimers(){for(const id of timers)clearTimeout(id);timers.clear();if(engine&&mode==="app")for(const p of replayed.values())engine.touch(p.x,p.y,false);replayed.clear();}
function stopApp(){
  gestures?.reset();clearTimers();epoch++;runningId=null;
  if(engine)engine.reset();log="";
}
function setMode(next){
  mode=next;if(next==="menu"){menuIdentity=null;menuStarted=performance.now();}render();renderCatalog();
}
function render(){
  const item=selected(),snapshot=mode==="app"&&engine?engine.snapshot():null;
  const values=snapshot?new Map(snapshot.cells.map(p=>[key(p),p.rgb])):null;
  let menu=null;
  if(mode==="menu"){
    if(menuIdentity!==item?.id){menuIdentity=item?.id;menuStarted=performance.now();}
    menu=makeMenuFrame(cells,geometry,item,performance.now()-menuStarted);
  }
  for(const [k,{button}] of screen){
    const color=menu?menu.frame.get(k):snapshot?colorOf(values.get(k)):"#070a0d";
    if(button.style.getPropertyValue("--rgb")!==color)button.style.setProperty("--rgb",color);
  }
  if(snapshot)log=snapshot.log||"";
  let label="",title="",help="";
  if(!initialized){label="Preparando…";title="Espera un instante";help="Cargando el motor y el catálogo virtual.";}
  else if(mode==="off"){label="Apagado";title="Encender";help="Mantén pulsado el maestro (la L de la esquina) durante 1,3 segundos.";}
  else if(mode==="menu"){
    label=item?"Menú · "+item.name:"Menú · Sin aplicaciones compatibles";title=geometry.wide?(menu?.kind==="text"?"Nombre en movimiento · Barras laterales":"Símbolo luminoso · Barras laterales"):"Clic · Doble clic";
    help=geometry.wide?"Toca la barra izquierda para la anterior, derecha para la siguiente y dentro para entrar. Mantén ambas barras 400 ms para volver. Mantén el maestro para apagar.":"Un toque cambia de aplicación; dos toques entran. Triple clic vuelve desde una app. Mantén el maestro para apagar.";
  }else{
    label="Ejecutando · "+(catalog.snapshot().entries.find(e=>e.id===runningId)?.name||runningId);
    title="Aplicación en marcha";help=geometry.wide?"Juega tocando los píxeles. Toca ambos extremos casi a la vez y mantenlos 400 ms para regresar al menú (en PC, Mayús + mantener un borde).":"Clic y doble clic se entregan a la aplicación. Tres clics vuelven al menú. Pulsación larga apaga.";
  }
  if($("device-status").textContent!==label)$("device-status").textContent=label;
  if($("device-help-title").textContent!==title)$("device-help-title").textContent=title;
  if($("device-help").textContent!==help)$("device-help").textContent=help;
  $("device-log").hidden=mode!=="app"||!log;$("device-log").textContent=log;
}
function replay(p,taps){
  const at=epoch;
  function schedule(ms,down){const id=setTimeout(()=>{timers.delete(id);if(epoch===at&&mode==="app"){engine.touch(p.x,p.y,down);if(down)replayed.set(key(p),p);else replayed.delete(key(p));render();}},ms);timers.add(id);}
  for(const tap of taps){schedule(tap.start,true);schedule(tap.start+Math.max(45,tap.duration),false);}
}
async function launch(){
  const item=selected();if(!item||busy)return;
  busy=true;renderCatalog();
  try{
    await catalog.load();const pack=await catalog.get(item.id);
    stopApp();
    const actual=engine.run(cells,pack.app);
    if(actual.length!==pack.bytes.length||actual.some((b,i)=>b!==pack.bytes[i]))throw Error("El paquete ejecutado no coincide con los bytes instalados.");
    catalog.select(item.id);runningId=item.id;last=performance.now();setMode("app");
  }catch(e){stopApp();report(e);setMode("menu");}
  finally{busy=false;renderCatalog();}
}
function command(e){
  if(!initialized||busy)return;
  if(e.type==="power"){stopApp();if(mode==="off"){restoreSelection();setMode("menu");}else setMode("off");}
  else if(e.type==="back"&&mode==="app"){stopApp();setMode("menu");}
  else if((e.type==="next"||e.type==="previous")&&mode==="menu"){const n=menuApps().length;if(n)selection=(selection+(e.type==="next"?1:n-1))%n;render();}
  else if(e.type==="enter"&&mode==="menu")launch();
  else if(e.type==="app-touch"&&mode==="app"){engine.touch(e.p.x,e.p.y,e.down);render();}
  else if(e.type==="app-replay"&&mode==="app")replay(e.p,e.taps);
}
function buildBoard(){
  screen.clear();const board=$("device-board");board.replaceChildren();
  const {minX,maxX,minY,maxY}=geometry,cols=maxX-minX+1,rows=maxY-minY+1;
  board.dataset.cols=cols;board.dataset.rows=rows;board.style.gridTemplateColumns="repeat("+cols+",minmax(0,1fr))";
  board.style.maxWidth=Math.min(520,Math.max(115,cols*90))+"px";
  const byKey=new Map(cells.map(p=>[key(p),p]));
  gestures=createGestures({geometry,getMode:()=>mode,emit:command});
  for(let y=minY;y<=maxY;y++)for(let x=minX;x<=maxX;x++){
    const p=byKey.get(x+","+y),b=document.createElement("button");b.className="cell"+(p?" occupied":"")+(p?.master?" master":"");
    b.type="button";b.setAttribute("aria-label",p?(p.master?"Maestro, ":"Píxel, ")+"fila "+(y-minY+1)+", columna "+(x-minX+1):"Sin pieza");
    board.append(b);if(!p){b.disabled=true;continue;}screen.set(key(p),{button:b,p});
    b.addEventListener("pointerdown",e=>{
      if(!initialized||busy)return;
      e.preventDefault();b.setPointerCapture(e.pointerId);
      const now=performance.now();gestures.press(e.pointerId,p,now);
      // PC: Shift + hold one edge emulates the second finger on the
      // opposite edge, using exactly the same chord recognition.
      if(e.shiftKey&&e.pointerType==="mouse"&&geometry.wide&&mode==="app"){
        const region=geometry.region(p);
        if(region==="left"||region==="right"){
          const opposite=region==="left"?geometry.maxX:geometry.minX;
          const q=cells.find(c=>c.x===opposite&&c.y===p.y)||cells.find(c=>c.x===opposite);
          if(q)gestures.press("shift-"+e.pointerId,q,now);
        }
      }
    });
    b.dataset.x=x;b.dataset.y=y;
    b.addEventListener("pointermove",e=>{
      if(!e.buttons&&e.pointerType==="mouse")return;
      const target=document.elementFromPoint(e.clientX,e.clientY)?.closest(".cell.occupied");
      if(target&&board.contains(target)){
        const q=byKey.get(target.dataset.x+","+target.dataset.y);
        if(q)gestures.move(e.pointerId,q,performance.now());
      }
    });
    b.addEventListener("pointerup",e=>{
      const now=performance.now();gestures.release(e.pointerId,now);gestures.release("shift-"+e.pointerId,now);
    });
    for(const ev of ["pointercancel","lostpointercapture"])b.addEventListener(ev,e=>{gestures.cancel(e.pointerId);gestures.cancel("shift-"+e.pointerId);});
    // Keyboard supports holding Space or Enter for power; no extra click handler.
    b.addEventListener("keydown",e=>{if(!e.repeat&&[" ","Enter"].includes(e.key)){e.preventDefault();gestures.press("key-"+key(p),p,performance.now());}});
    b.addEventListener("keyup",e=>{if([" ","Enter"].includes(e.key)){e.preventDefault();gestures.release("key-"+key(p),performance.now());}});
  }
  fullscreen?.resize();render();
}
function changeLayout(layout){
  if(busy||!initialized)return;
  try{const next=validateLayout(layout);contiguous(next);
    if(mode==="app"&&!confirm("Cambiar la malla detiene la aplicación. ¿Continuar?"))return;
    localStorage.setItem(DEVICE_LAYOUT,JSON.stringify(next));
    stopApp();cells=next;geometry=meshGeometry(cells);restoreSelection();mode="off";buildBoard();renderCatalog();report("");
  }catch(e){report(e);}
}
async function installExample(id,allowReplace=false){
  const ex=examples.find(e=>e[0]===id);if(!ex)throw Error("Ejemplo no disponible.");
  const response=await fetch(new URL("../lua/"+id+".lua",import.meta.url),{cache:"no-store"});
  if(!response.ok)throw Error("No se pudo cargar el ejemplo.");
  const source=await response.text();
  const bytes=compiler.run(template(ex[3]),{id,name:ex[1],version:"1.0.0",source});
  compiler.reset();await catalog.install(bytes,{replace:allowReplace});
}
$("device-one").onclick=()=>changeLayout(rectangle(1,1));
$("device-seven").onclick=()=>changeLayout(rectangle(7,5));
$("device-studio-layout").onclick=()=>{try{changeLayout(studioLayout());}catch(e){report(e);}};
$("device-rectangle").onsubmit=e=>{e.preventDefault();try{changeLayout(rectangle($("device-width").valueAsNumber,$("device-height").valueAsNumber));}catch(e){report(e);}};
for(const [id,name] of examples){const option=document.createElement("option");option.value=id;option.textContent=name;$("device-example").append(option);}
$("device-install").onclick=async()=>{
  if(busy||mode==="app")return;const id=$("device-example").value;
  const old=catalog.snapshot().entries.find(e=>e.id===id);
  if(old&&!confirm("¿Actualizar "+old.name+" con el ejemplo original?"))return;
  busy=true;renderCatalog();try{await catalog.load();await installExample(id,!!old);restoreSelection();report("");render();}catch(e){report(e);}finally{busy=false;renderCatalog();}
};
window.addEventListener("blur",()=>{gestures?.reset();clearTimers();});
document.addEventListener("visibilitychange",()=>{if(document.hidden){gestures?.reset();clearTimers();}});
window.addEventListener("storage",async e=>{if(e.key==="tacmag-device-v1"&&mode!=="app"&&!busy){try{await catalog.load();restoreSelection();render();renderCatalog();}catch(err){report(err);}}});
fullscreen=setupFullscreen({panel:$("device-panel"),viewport:$("device-viewport"),board:$("device-board"),button:$("device-fullscreen"),onChange:()=>{},releaseTouches:()=>{gestures?.reset();clearTimers();}});
async function init(){
  try{
    try{const saved=localStorage.getItem(DEVICE_LAYOUT);const l=saved?validateLayout(JSON.parse(saved)):studioLayout();contiguous(l);cells=l;geometry=meshGeometry(cells);}catch{}
    buildBoard();await catalog.load();
    [engine,compiler]=await Promise.all([getEngine(),getEngine()]);
    if(!catalog.snapshot().initialized)for(const id of starter)await installExample(id);
    restoreSelection();initialized=true;setMode("off");
  }catch(e){report(e);}
}
function tick(now){
  const dt=Math.max(0,Math.min(100,Math.floor(now-last)));last=now;
  if(initialized){gestures?.advance(now);if(mode==="app"&&!busy&&dt)engine.step(dt);render();}
  requestAnimationFrame(tick);
}
init();requestAnimationFrame(tick);
