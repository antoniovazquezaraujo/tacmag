import createModule from "./runtime/tacmag-runtime.mjs";

export const SIDE = 8;
export function validateLayout(cells) {
  if (!Array.isArray(cells) || cells.length < 1 || cells.length > SIDE*SIDE ||
      cells.filter(c => c.master === true).length !== 1) throw Error("Coloca exactamente un maestro.");
  const coords = new Set();
  for (const c of cells) {
    if (!Number.isInteger(c.x) || !Number.isInteger(c.y) || c.x<0 || c.x>=SIDE ||
        c.y<0 || c.y>=SIDE || typeof c.master!=="boolean") throw Error("Celda inválida.");
    const key=`${c.x},${c.y}`;
    if(coords.has(key)) throw Error("Dos piezas ocupan la misma celda.");
    coords.add(key);
  }
  return [...cells].sort((a,b)=>Number(b.master)-Number(a.master));
}
export function validateApplication({id,name,version,source}) {
  const size=new TextEncoder().encode(source).length;
  if(typeof source!=="string" || source.includes("\0") || size<1 || size>65536)
    throw Error("El código Lua debe ocupar entre 1 y 65.536 bytes de texto.");
  if(!/^[a-z0-9-]{1,31}$/.test(id)) throw Error("ID: 1–31 caracteres, minúsculas, cifras o guiones.");
  if(typeof name!=="string" || /[\r\n\0]/.test(name) || new TextEncoder().encode(name).length>47)
    throw Error("Nombre: máximo 47 bytes, sin saltos de línea.");
  if(!/^\d{1,4}\.\d{1,4}\.\d{1,4}$/.test(version)) throw Error("Versión: tres números de 0 a 9999 (p. ej. 1.0.0).");
  return {id,name,version:version.split(".").map(Number),source,size};
}
export async function makeEngine(options={}) {
  const m=await createModule(options);
  const c=(n,ret,args)=>m.cwrap("studio_"+n,ret,args);
  const reset=c("reset",null,[]),add=c("add","number",["number","number","number"]),
    remove=c("remove","number",["number","number"]),step=c("step",null,["number"]),
    touch=c("touch","number",["number","number","number"]),led=c("led","number",["number","number"]),
    count=c("shape_count","number",[]),log=c("log","string",[]),err=c("error","string",[]),
    pack=c("package_ptr","number",[]),packSize=c("package_size","number",[]),
    run=c("run","number",["string","string","number","number","number","string","number"]);
  let cells=[];
  function prepare(layout){
    cells=validateLayout(layout); reset();
    for(const p of cells) if(!add(p.x,p.y,Number(p.master))) throw Error("No se pudo colocar la pieza.");
    for(let i=0;i<4;i++)step(1000); // settle discovery before starting app
  }
  return {
    prepare,
    run(layout,app){
      const a=validateApplication(app);
      prepare(layout);
      if(!run(a.id,a.name,...a.version,a.source,a.size)) {
        const error=err(); reset(); cells=[]; throw Error(error || "Error de Lua.");
      }
      step(100);
      return this.package();
    },
    package(){return m.HEAPU8.slice(pack(),pack()+packSize());},
    add(x,y){
      if(!add(x,y,0)) throw Error("No se pudo añadir la pieza.");
      cells.push({x,y,master:false});
    },
    remove(x,y){
      if(!remove(x,y)) throw Error("No se pudo retirar la pieza.");
      cells=cells.filter(p=>p.x!==x||p.y!==y);
    },
    touch(x,y,pressed){return Boolean(touch(x,y,Number(pressed)));},
    step(ms){if(!Number.isInteger(ms)||ms<0||ms>10000)throw Error("Tiempo inválido.");while(ms>0){const n=Math.min(ms,1000);step(n);ms-=n;}},
    reset(){reset();cells=[];},
    snapshot(){return {cells:cells.map(p=>({...p,rgb:led(p.x,p.y)})),discovered:count(),log:log()};}
  };
}
