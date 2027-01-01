import test from "node:test";
import assert from "node:assert/strict";
import {createRemoteHandler} from "./remote.mjs";
import {fromHash} from "../simulator/studio/project.mjs";
const url="https://studio.example/studio/index.html";
const cells=[{x:0,y:0,master:true},{x:1,y:0,master:false}];
const app={id:"luz-derecha",name:"Luz derecha",version:"1.0.0",source:'tacmag.on_touch(function(p) local q=tacmag.pixel_at(p.x+1,p.y); if q then tacmag.light(q,"#00ffaa") end end)'};
const handler=createRemoteHandler({studioUrl:url,apiText:"API real",examples:[{id:app.id,name:app.name,description:"Prueba",cells,app}]});
async function rpc(method,params,id=1){const r=await handler.fetch(new Request("https://mcp.example/mcp",{method:"POST",body:JSON.stringify({jsonrpc:"2.0",id,method,params})}));return r.json();}
test("MCP stateless discovery/list/consulta",async()=>{
 const discover=await rpc("server/discover");assert.ok(discover.result.supportedVersions.includes("2026-07-28"));
 assert.equal((await rpc("tools/list")).result.tools.length,4);
 assert.match((await rpc("tools/call",{name:"tacmag_api"})).result.content[0].text,/API real/);
 assert.equal(JSON.parse((await rpc("tools/call",{name:"tacmag_example",arguments:{id:app.id}})).result.content[0].text).app.source,app.source);
});
test("Petición MCP devuelve enlace que Studio descodifica sin pérdida",async()=>{
 const r=await rpc("tools/call",{name:"tacmag_project",arguments:{cells,app}});
 const text=r.result.content[0].text;const match=text.match(/\((https:[^\s)]+)\)/);assert.ok(match);
 const project=fromHash(new URL(match[1]).hash);assert.deepEqual(project.app,app);assert.deepEqual(project.cells,cells);
});
test("Proyecto inválido se rechaza; grande usa JSON en vez de URL rota",async()=>{
 const invalid=await rpc("tools/call",{name:"tacmag_project",arguments:{cells:[],app}});assert.equal(invalid.result.isError,true);
 const long=await rpc("tools/call",{name:"tacmag_project",arguments:{cells,app:{...app,source:"--"+"a".repeat(15000)}}});
 assert.match(long.result.content[0].text,/JSON completo/);
 assert.doesNotMatch(long.result.content[0].text,/#tacmag-project=/);
});
