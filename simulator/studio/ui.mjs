import {setupFullscreen} from "./fullscreen.mjs?v=fullscreen-02";
import {createCatalog} from "./device-catalog.mjs?v=os-01";
import {setupUsbUi} from "./usb-ui.mjs";
import {makeProject,parseReply} from "./project.mjs";
import {makePrompt} from "./ai.mjs?v=frames-02";
import {examples,template,rectangle} from "./examples.mjs?v=presence-01";
const $=id=>document.getElementById(id);
const SOURCE='-- Toca un píxel para iluminarlo\ntacmag.on_touch(function(pixel)\n  tacmag.light(pixel, "#00ff88", 0.6)\nend)\n';
let cells=template(3),mode="add",ready=false,running=false,starting=false,epoch=0,bytes=null,signature="",fetchEpoch=0;
const held=new Map();
let lastRgb=[];
let usbUi=null,fullscreen=null,modeBeforeFullscreen=null;
const key=(x,y)=>`${x},${y}`;
const board=$("board"),buttons=new Map();
const worker=new Worker(new URL("./worker.mjs?v=presence-01",import.meta.url),{type:"module"});
function app(){return {id:$("app-id").value.trim(),name:$("app-name").value,version:$("version").value.trim(),source:$("source").value};}
function sig(){return JSON.stringify(app());}
function error(msg){$("error").hidden=!msg;$("error").textContent=msg||"";}
function invalidate(){bytes=null;signature="";controls();}
function controls(){
  $("run").disabled=!ready||starting||!cells.length;
  $("stop").disabled=!running&&!starting;
  $("export-package").disabled=!bytes||sig()!==signature;
  $("virtual-install").disabled=!bytes||sig()!==signature;
  $("package-info").textContent=bytes&&sig()===signature?`Paquete probado: ${bytes.length} bytes. Ejecutar otra versión generará otro paquete.`:"Ejecuta esta versión del programa para descargar su paquete.";
  usbUi?.update();
}
function save(){
  try{localStorage.setItem("tacmag-studio-v1",JSON.stringify({cells,app:app(),example:$("example").value}));}catch{}
}
function render(rgb=null){
  if(rgb!==null)lastRgb=rgb;
  const values=new Map(lastRgb.map(p=>[key(p.x,p.y),p.rgb]));
  const compact=mode==="touch"&&cells.length>0;
  const xs=cells.map(c=>c.x),ys=cells.map(c=>c.y);
  const minX=compact?Math.min(...xs):0,maxX=compact?Math.max(...xs):7;
  const minY=compact?Math.min(...ys):0,maxY=compact?Math.max(...ys):7;
  const geometryChanged=board.dataset.cols!==String(maxX-minX+1)||board.dataset.rows!==String(maxY-minY+1);
  board.dataset.cols=String(maxX-minX+1); board.dataset.rows=String(maxY-minY+1);
  board.style.gridTemplateColumns=`repeat(${maxX-minX+1},minmax(0,1fr))`;
  board.style.maxWidth=compact?`${Math.min(520,Math.max(160,(maxX-minX+1)*120))}px`:"520px";
  const present=new Map(cells.map(p=>[key(p.x,p.y),p]));
  for(const [k,b] of buttons){
    const c=present.get(k),v=values.get(k);
    const x=Number(b.dataset.x),y=Number(b.dataset.y);
    b.hidden=x<minX||x>maxX||y<minY||y>maxY;
    b.classList.toggle("occupied",!!c);b.classList.toggle("master",!!c?.master);
    b.textContent=c?"":"·";
    b.setAttribute("aria-label",`Fila ${Number(b.dataset.y)+1}, columna ${Number(b.dataset.x)+1}: ${c?.master?"maestro":c?"píxel":"vacía"}`);
    b.style.setProperty("--rgb",v!=null&&v>=0?"#"+v.toString(16).padStart(6,"0"):"#080b10");
  }
  $("counts").textContent=`${cells.length} piezas`;
  if(geometryChanged)fullscreen?.resize();
}
function send(type,extra={}){worker.postMessage({type,epoch,...extra});}
function same(a,b){return a.x===b.x&&a.y===b.y;}
function enter(pointer,p){
  if(![...held.values()].some(q=>same(q,p)))send("touch",{...p,down:true});
  held.set(pointer,p);buttons.get(key(p.x,p.y))?.classList.add("pressed");
}
function leave(pointer){
  const p=held.get(pointer);if(!p)return;held.delete(pointer);
  if(![...held.values()].some(q=>same(q,p))){send("touch",{...p,down:false});buttons.get(key(p.x,p.y))?.classList.remove("pressed");}
}
function releaseAll(){for(const pointer of [...held.keys()])leave(pointer);}
function stop(){releaseAll();epoch++;running=false;starting=false;send("stop");$("status").textContent="Detenido";render([]);controls();}
function setLayout(layout){fetchEpoch++;stop();cells=layout;error("");setMode("add");render();save();controls();}
function setTemplate(n){setLayout(template(n));}
function setMode(m){releaseAll();mode=m;for(const b of document.querySelectorAll("[data-mode]"))b.setAttribute("aria-pressed",String(b.dataset.mode===m));render();}
function edit(x,y){
  if(starting)return;
  const i=cells.findIndex(c=>c.x===x&&c.y===y);
  if(mode==="add"){
    if(i>=0)return;
    const c={x,y,master:cells.length===0};cells.push(c);if(running)send("add",{x,y});
  }else if(mode==="remove"){
    if(i<0)return;
    if(cells[i].master){error("Para retirar el maestro, vacía la malla.");return;}
    cells.splice(i,1);if(running)send("remove",{x,y});
  }
  error("");render();save();controls();
}
for(let y=0;y<8;y++)for(let x=0;x<8;x++){
  const b=document.createElement("button");b.className="cell";b.dataset.x=x;b.dataset.y=y;
  const p={x,y};buttons.set(key(x,y),b);board.appendChild(b);
  b.addEventListener("pointerdown",e=>{
    if(mode!=="touch"||!running)return;
    if(!cells.some(c=>c.x===x&&c.y===y))return;
    e.preventDefault();b.setPointerCapture(e.pointerId);enter(e.pointerId,p);
  });
  b.addEventListener("pointermove",e=>{
    const old=held.get(e.pointerId);if(!old)return;
    const target=document.elementFromPoint(e.clientX,e.clientY)?.closest(".cell");
    if(!target||target.hidden)return;
    const next={x:Number(target.dataset.x),y:Number(target.dataset.y)};
    if(same(old,next)||!cells.some(q=>same(q,next)))return;
    // The real gesture overlaps the next touch with the old one.
    if(![...held.values()].some(q=>same(q,next)))send("touch",{...next,down:true});
    leave(e.pointerId);held.set(e.pointerId,next);target.classList.add("pressed");
  });
  const up=e=>leave(e.pointerId);
  for(const event of ["pointerup","pointercancel","lostpointercapture"])b.addEventListener(event,up);
  b.addEventListener("click",e=>{if(mode!=="touch")edit(x,y);else if(e.detail===0&&running){send("touch",{...p,down:true});const at=epoch;setTimeout(()=>{if(at===epoch&&running)send("touch",{...p,down:false});},80);}});
}
for(const b of document.querySelectorAll("[data-mode]"))b.onclick=()=>setMode(b.dataset.mode);
for(const [id,n] of [["empty",0],["one",1],["three",3],["nine",9],["large",35]])$(id).onclick=()=>setTemplate(n);
$("rectangle-form").addEventListener("submit",e=>{
  e.preventDefault();
  try{setLayout(rectangle($("rect-width").valueAsNumber,$("rect-height").valueAsNumber));}
  catch(err){error(err.message);}
});
for(const [id,label] of examples){const o=document.createElement("option");o.value=id;o.textContent=label;$("example").appendChild(o);}
$("source").value=SOURCE;
try {
  const saved=JSON.parse(localStorage.getItem("tacmag-studio-v1")||"null");
  if(saved&&saved.app&&Array.isArray(saved.cells)){cells=saved.cells;$("source").value=saved.app.source;$("app-id").value=saved.app.id;$("app-name").value=saved.app.name;$("version").value=saved.app.version;$("example").value=saved.example||"";}
}catch{}
function exampleHelp(){const ex=examples.find(x=>x[0]===$("example").value);$("example-help").textContent=ex?.[2]||"Escribe tu propio programa o abre un archivo Lua.";$("reload-example").disabled=!ex;}
$("example").onchange=async()=>{
  const ex=examples.find(x=>x[0]===$("example").value);exampleHelp();
  const req=++fetchEpoch;if(!ex){save();return;}
  try{const response=await fetch(new URL("../lua/"+ex[0]+".lua",import.meta.url),{cache:"no-store"});if(!response.ok)throw Error("No se pudo cargar el ejemplo.");const src=await response.text();if(req!==fetchEpoch)return;
    stop();cells=template(ex[3]);$("source").value=src;$("app-id").value=ex[0];$("app-name").value=ex[1];$("version").value="1.0.0";invalidate();render();save();error("");
  }catch(e){if(req===fetchEpoch)error(e.message);}
};
$("reload-example").onclick=()=>{if(confirm("¿Restaurar el código y la malla originales de este ejemplo? Se perderán sus cambios locales.")) $("example").onchange();};
for(const id of ["app-id","app-name","version","source"])$(id).addEventListener("input",()=>{fetchEpoch++;invalidate();save();});
$("run").onclick=()=>{releaseAll();epoch++;starting=true;running=false;invalidate();$("status").textContent="Ejecutando…";$("log").textContent="";error("");send("run",{cells,app:app()});signature=sig();save();controls();};
$("stop").onclick=stop;
worker.onmessage=({data:m})=>{
  if(m.type==="ready"){ready=true;$("status").textContent="Motor listo";controls();return;}
  if(m.type==="fatal"){ready=false;running=starting=false;error(m.error);controls();return;}
  if(m.epoch!==epoch)return;
  if(m.type==="running"){running=true;starting=false;bytes=m.bytes;setMode("touch");$("status").textContent="Lua en ejecución";controls();if(!fullscreen?.isExpanded()&&matchMedia("(max-width:760px)").matches)$("board-panel").scrollIntoView({block:"start"});}
  if(m.type==="snapshot"){render(m.cells);$("counts").textContent=`${cells.length} piezas · ${m.discovered} descubiertas`;$("log").textContent=m.log||"Sin mensajes de la aplicación.";}
  if(m.type==="error"){starting=false;error(m.error);$("status").textContent=running?"Error de interacción":"Error en Lua";controls();}
};
worker.onerror=e=>{ready=false;running=starting=false;error(e.message||"El motor no pudo iniciarse. Abre Studio desde un servidor HTTP/HTTPS.");controls();};
window.addEventListener("blur",releaseAll);
document.addEventListener("visibilitychange",()=>{if(document.hidden)releaseAll();});
$("open").onclick=()=>$("file").click();
$("file").onchange=async()=>{const f=$("file").files[0];if(!f)return;if(f.size>65536){error("El archivo excede 64 KiB.");return;}const req=++fetchEpoch;const src=await f.text();if(req!==fetchEpoch)return;stop();$("source").value=src;$("example").value="";$("app-id").value=f.name.replace(/\.lua$/i,"").toLowerCase().replace(/[^a-z0-9-]/g,"-").slice(0,31)||"mi-app";$("app-name").value=$("app-id").value;exampleHelp();invalidate();save();$("file").value="";};
function download(data,name,type){const url=URL.createObjectURL(new Blob([data],{type}));const a=document.createElement("a");a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),2000);}
$("export-lua").onclick=()=>download($("source").value,(app().id||"mi-app").replace(/[^a-z0-9-]/g,"-")+".lua","text/plain;charset=utf-8");
$("export-package").onclick=()=>{if(bytes&&sig()===signature)download(bytes,app().id+".tacmag","application/octet-stream");};
$("virtual-install").onclick=async()=>{
  if(!bytes||sig()!==signature)return;
  const packageBytes=bytes.slice(),current=app(),cat=createCatalog(localStorage);
  try{
    await cat.load();const old=cat.snapshot().entries.find(e=>e.id===current.id);
    if(old&&!confirm("¿Actualizar "+old.name+" en el dispositivo virtual?"))return;
    await cat.install(packageBytes,{replace:!!old});
    $("virtual-install-status").textContent=current.name+" instalada. Abre TacMag OS para seleccionarla; no se ha enviado al hardware.";
  }catch(e){error(e.message);}
};
fullscreen=setupFullscreen({panel:$("board-panel"),viewport:$("board-viewport"),board,button:$("fullscreen"),
  onChange:expanded=>{
    if(expanded){modeBeforeFullscreen=mode;setMode("touch");}
    else if(modeBeforeFullscreen!==null){setMode(modeBeforeFullscreen);modeBeforeFullscreen=null;}
    render();controls();
  },releaseTouches:releaseAll});
exampleHelp();render();controls();

// Bring-your-own-AI workflow: no API keys, model calls, or traffic to a
// provider. The user decides when to copy, share, preview, apply and run.
let importCandidate=null;
const aiError=msg=>{$("ai-error").hidden=!msg;$("ai-error").textContent=msg||"";};
function currentForAi(){
  const currentCells=cells.length?cells:template(1);
  // A draft may have a blank source or invalid metadata; a new request
  // can still start from the safe default project.
  try{return makeProject(currentCells,app());}
  catch{return makeProject(currentCells,{id:"mi-app",name:"Mi aplicación",version:"1.0.0",source:SOURCE});}
}
function promptText(){
  const current=currentForAi();
  if($("ai-current").checked){
    // Never silently substitute unrelated code if the user requested edits.
    makeProject(current.cells,app());
  }
  const prompt=makePrompt({idea:$("ai-idea").value,cells:current.cells,app:$("ai-current").checked?app():current.app,includeSource:$("ai-current").checked});
  $("ai-prompt").value=prompt;$("ai-prompt-details").open=true;return prompt;
}
async function clipboard(text){
  if(navigator.clipboard?.writeText){try{await navigator.clipboard.writeText(text);return true;}catch{}}
  $("ai-prompt").focus();$("ai-prompt").select();return false;
}
$("ai-copy").onclick=async()=>{try{aiError("");const text=promptText(),copied=await clipboard(text);
  $("ai-copy-status").textContent=copied?"Petición copiada. Abre tu asistente y pégala en un chat.":"Petición seleccionada. Usa Copiar en tu teléfono y pégala en tu asistente.";
}catch(e){aiError(e.message);}};
$("ai-share").onclick=async()=>{try{aiError("");const text=promptText();
  if(navigator.share){try{await navigator.share({title:"Mi aplicación TacMag",text});$("ai-copy-status").textContent="Petición enviada a la aplicación que elegiste.";return;}catch(e){if(e.name==="AbortError")return;}}
  const copied=await clipboard(text);$("ai-copy-status").textContent=copied?"Petición copiada: abre tu asistente.":"Selecciona y copia el texto preparado.";
}catch(e){aiError(e.message);}};
function previewImport(text){
  try{
    importCandidate=parseReply(text,currentForAi());aiError("");
    $("ai-review").hidden=false;
    $("ai-summary").textContent=`${importCandidate.app.name} · ${importCandidate.app.id} · v${importCandidate.app.version} · ${importCandidate.cells.length} píxeles`;
    $("ai-source-preview").textContent=importCandidate.app.source;
    $("ai-review").scrollIntoView({block:"nearest"});
  }catch(e){importCandidate=null;$("ai-review").hidden=true;aiError(e.message);}
}
$("ai-preview").onclick=()=>previewImport($("ai-response").value);
$("ai-response").addEventListener("input",()=>{importCandidate=null;$("ai-review").hidden=true;aiError("");});
$("ai-discard").onclick=()=>{importCandidate=null;$("ai-review").hidden=true;$("ai-response").value="";};
$("ai-apply").onclick=()=>{
  if(!importCandidate)return;
  fetchEpoch++;stop();cells=importCandidate.cells;
  $("app-id").value=importCandidate.app.id;$("app-name").value=importCandidate.app.name;
  $("version").value=importCandidate.app.version;$("source").value=importCandidate.app.source;
  $("example").value="";exampleHelp();invalidate();setMode("add");render([]);save();controls();
  importCandidate=null;$("ai-review").hidden=true;$("ai-response").value="";
  $("editor-panel").scrollIntoView({block:"start"});$("status").textContent=ready?"Importada; pulsa Ejecutar":"Importada; cargando motor";
};
$("ai-import-file").onclick=()=>$("ai-file").click();
$("ai-file").onchange=async()=>{const f=$("ai-file").files[0];if(!f)return;
  if(f.size>300000){aiError("El archivo supera el límite de importación.");return;}
  const text=await f.text();$("ai-response").value=text;previewImport(text);$("ai-file").value="";
};
$("export-project").onclick=()=>{try{const p=makeProject(cells,app());download(JSON.stringify(p,null,2),p.app.id+".json","application/json");}catch(e){error(e.message);}};
function importFromHash(){
  if(!location.hash.startsWith("#tacmag-project="))return;
  const importedHash=location.hash;
  history.replaceState(null,"",location.pathname+location.search);
  $("ai-response").value=importedHash;previewImport(importedHash);
}
window.addEventListener("hashchange",importFromHash);
importFromHash();

usbUi=setupUsbUi({getTestedPackage:()=>bytes&&sig()===signature?bytes:null});
controls();
