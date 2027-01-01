import {McpServer} from "@modelcontextprotocol/sdk/server/mcp.js";
import {StdioServerTransport} from "@modelcontextprotocol/sdk/server/stdio.js";
import {z} from "zod";
import {readFile} from "node:fs/promises";
import {createHash} from "node:crypto";
import {makeEngine} from "../simulator/studio/engine.mjs";
import {examples,template} from "../simulator/studio/examples.mjs";

const server=new McpServer({name:"tacmag-lab",version:"0.1.0"});
const apiPath=new URL("../firmware/rp2354-master/lua-api.md",import.meta.url);
const wasm=await readFile(new URL("../simulator/studio/runtime/tacmag-runtime.wasm",import.meta.url));
const coord=z.number().int().min(0).max(7);
const cell=z.object({x:coord,y:coord,master:z.boolean()});
const application=z.object({
  id:z.string().regex(/^[a-z0-9-]{1,31}$/),name:z.string().max(47),
  version:z.string().regex(/^\d{1,4}\.\d{1,4}\.\d{1,4}$/),
  source:z.string().min(1).max(65536)
});
const event=z.discriminatedUnion("type",[
  z.object({type:z.literal("wait"),ms:z.number().int().min(0).max(10000)}),
  z.object({type:z.literal("touch"),x:coord,y:coord}),
  z.object({type:z.literal("release"),x:coord,y:coord}),
  z.object({type:z.literal("add"),x:coord,y:coord}),
  z.object({type:z.literal("remove"),x:coord,y:coord})
]);
const scenario={cells:z.array(cell).min(1).max(64),app:application,
  events:z.array(event).max(60).default([])};
const ok=x=>({content:[{type:"text",text:JSON.stringify(x)}]});
const safe=fn=>async(args)=>{try{return await fn(args)}catch(e){return {isError:true,content:[{type:"text",text:e.message}]}}};
/* Simulations are isolated in fresh WASM instances; no serial, filesystem
 * access by Lua, or network in the guest. The caller supplies complete source. */
async function simulate({cells,app,events}){
  if(events.reduce((n,e)=>n+(e.ms||0),0)>30000)throw Error("Máximo 30 segundos virtuales por prueba.");
  const engine=await makeEngine({wasmBinary:wasm});
  try {
    const packageBytes=engine.run(cells,app);
    let elapsed=0,observations=[];
    for(const ev of events){
      if(ev.type==="wait"){engine.step(ev.ms);elapsed+=ev.ms;}
      else if(ev.type==="touch"||ev.type==="release"){
        if(!engine.touch(ev.x,ev.y,ev.type==="touch"))throw Error("No hay píxel utilizable en esas coordenadas.");
      }else if(ev.type==="add")engine.add(ev.x,ev.y);
      else if(ev.type==="remove")engine.remove(ev.x,ev.y);
      observations.push({event:ev,at_ms:elapsed,discovered:engine.snapshot().discovered});
    }
    const s=engine.snapshot();
    return {packageBytes,observations,discovered:s.discovered,log:s.log,
      pixels:s.cells.map(({rgb,...c})=>({...c,rgb:rgb.toString(16).padStart(6,"0")}))};
  }finally{engine.reset();}
}
server.registerTool("tacmag_api",{description:"Lee la referencia normativa de la API Lua y sus límites. Usa funciones reales, no inventes otras.",inputSchema:{}},safe(async()=>({content:[{type:"text",text:await readFile(apiPath,"utf8")}]})));
server.registerTool("tacmag_examples",{description:"Lista aplicaciones Lua reales de TacMag, con la geometría sugerida.",inputSchema:{}},safe(async()=>ok(examples.map(([id,name,description,n])=>({id,name,description,cells:template(n)})))));
server.registerTool("tacmag_example",{description:"Obtiene el código y la malla de un ejemplo del catálogo.",inputSchema:{id:z.string()}},safe(async({id})=>{
  const ex=examples.find(x=>x[0]===id);if(!ex)throw Error("Ejemplo inexistente.");
  return ok({app:{id,name:ex[1],version:"1.0.0",source:await readFile(new URL("../simulator/lua/"+id+".lua",import.meta.url),"utf8")},cells:template(ex[3])});
}));
server.registerTool("tacmag_simulate",{description:"Ejecuta Lua real sobre el maestro y esclavos virtuales C/WASM. Coordenadas físicas de entrada 0..7, las de Lua son relativas a la forma descubierta. Envía eventos touch/release/add/remove/wait y devuelve RGB y log. Solo prueba virtual; espera después de los eventos para que lleguen las tramas.",inputSchema:scenario},safe(async(args)=>{
  const {packageBytes,...result}=await simulate(args);return ok({...result,package_sha256:createHash("sha256").update(packageBytes).digest("hex")});
}));
server.registerTool("tacmag_package",{description:"Crea y prueba el paquete v1 exacto de una aplicación; devuelve el contenido base64 y SHA-256. No instala nada en hardware. Los resultados son virtuales y no prueban seguridad eléctrica.",inputSchema:scenario},safe(async(args)=>{
  const {packageBytes,...result}=await simulate(args);
  return ok({...result,filename:args.app.id+".tacmag",base64:Buffer.from(packageBytes).toString("base64"),sha256:createHash("sha256").update(packageBytes).digest("hex")});
}));
await server.connect(new StdioServerTransport());
