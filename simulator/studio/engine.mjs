import createModule from "./runtime/tacmag-runtime.mjs?v=presence-01";

import { validateLayout, validateApplication } from "./validation.mjs";
export { SIDE, validateLayout, validateApplication } from "./validation.mjs";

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
