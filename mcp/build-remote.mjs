import {readFile,writeFile} from "node:fs/promises";
import {examples,template} from "../simulator/studio/examples.mjs";
const [output,studioUrl]=process.argv.slice(2);
if(!output||!studioUrl)throw Error("Uso: node mcp/build-remote.mjs <worker/index.js> <https://.../studio/index.html>");
const url=new URL(studioUrl);
if(url.protocol!=="https:"||url.username||url.password||url.hash)throw Error("Studio requiere una URL HTTPS sin credenciales ni fragmento.");
const modules=["../simulator/studio/validation.mjs","../simulator/studio/project.mjs","./remote.mjs"];
// Each is dependency-free except for imports between these exact modules.
// Concatenate in dependency order, preserving the actual shared functions.
const code=(await Promise.all(modules.map(file=>readFile(new URL(file,import.meta.url),"utf8"))))
 .map(s=>s.replace(/^import [^\n]+;\n/gm,"").replace(/^export /gm,"")).join("\n");
const apiText=await readFile(new URL("../firmware/rp2354-master/lua-api.md",import.meta.url),"utf8");
const catalogue=await Promise.all(examples.map(async([id,name,description,n])=>({
  id,name,description,cells:template(n),app:{id,name,version:"1.0.0",source:await readFile(new URL("../simulator/lua/"+id+".lua",import.meta.url),"utf8")}
})));
await writeFile(output,code+"\nexport default createRemoteHandler("+JSON.stringify({studioUrl:url.href,apiText,examples:catalogue})+");\n");
