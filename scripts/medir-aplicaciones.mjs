// Tamaños de los ejemplos que realmente ejecuta TacMag Studio.
// Ejecutar: node scripts/medir-aplicaciones.mjs [--json]
import {readFile} from "node:fs/promises";
import {makeEngine} from "../simulator/studio/engine.mjs";
import {examples,template} from "../simulator/studio/examples.mjs";

const wasmBinary=await readFile(new URL("../simulator/studio/runtime/tacmag-runtime.wasm",import.meta.url));
const engine=await makeEngine({wasmBinary});
const rows=[];
for(const [id,name,,n] of examples){
  const source=await readFile(new URL("../simulator/lua/"+id+".lua",import.meta.url),"utf8");
  const sourceBytes=Buffer.byteLength(source,"utf8");
  const packageBytes=engine.run(template(n),{id,name,version:"1.0.0",source}).length;
  rows.push({id,name,sourceBytes,packageBytes});
}
rows.sort((a,b)=>a.packageBytes-b.packageBytes);
const totals=rows.reduce((t,r)=>({sourceBytes:t.sourceBytes+r.sourceBytes,
                                 packageBytes:t.packageBytes+r.packageBytes}),
                         {sourceBytes:0,packageBytes:0});
if(process.argv.includes("--json"))console.log(JSON.stringify({apps:rows,totals},null,2));
else{
  console.log("| Aplicación | Fuente (B) | Paquete (B) |\n|---|---:|---:|");
  for(const r of rows)console.log(`| ${r.name} | ${r.sourceBytes} | ${r.packageBytes} |`);
  console.log(`| **Total (${rows.length})** | **${totals.sourceBytes}** | **${totals.packageBytes}** |`);
}
