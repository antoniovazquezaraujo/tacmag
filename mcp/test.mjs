import test from "node:test";
import assert from "node:assert/strict";
import {Client} from "@modelcontextprotocol/sdk/client/index.js";
import {StdioClientTransport} from "@modelcontextprotocol/sdk/client/stdio.js";
import {fileURLToPath} from "node:url";
test("MCP real por stdio: herramientas, ejemplo, simulación y paquete",async()=>{
  const client=new Client({name:"tacmag-test",version:"1.0.0"});
  await client.connect(new StdioClientTransport({command:process.execPath,args:[fileURLToPath(new URL("./server.mjs",import.meta.url))]}));
  try{
    const list=await client.listTools();assert.equal(list.tools.length,5);
    const get=async(name,args={})=>{const r=await client.callTool({name,arguments:args});assert.ok(!r.isError,r.content[0]?.text);return JSON.parse(r.content[0].text);};
    const {app,cells}=await get("tacmag_example",{id:"luz-derecha"});
    const p=cells[0],right=cells.find(c=>c.x===p.x+1&&c.y===p.y);
    const events=[{type:"touch",x:p.x,y:p.y},{type:"wait",ms:100},{type:"release",x:p.x,y:p.y},{type:"wait",ms:100}];
    const args={app,cells,events};const r=await get("tacmag_simulate",args);
    assert.notEqual(r.pixels.find(c=>c.x===right.x&&c.y===right.y).rgb,"000000");
    const pack=await get("tacmag_package",args);
    assert.equal(pack.sha256,r.package_sha256);assert.ok(Buffer.from(pack.base64,"base64").toString().startsWith("TACMAG-APP 1\n"));
    const bad=await client.callTool({name:"tacmag_simulate",arguments:{...args,app:{...app,source:"while true do end"}}});assert.equal(bad.isError,true);
  }finally{await client.close();}
});
