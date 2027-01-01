import test from "node:test";
import assert from "node:assert/strict";
import {makeProject,asLink,fromHash,parseReply,normalizeProject} from "../studio/project.mjs";
import {makePrompt} from "../studio/ai.mjs";
import {template} from "../studio/examples.mjs";
const app={id:"mi-app",name:"Mi aplicación",version:"1.2.3",source:'tacmag.log("¡Hola! ✨")'};
const project=makeProject(template(3),app);
test("Proyecto Unicode viaja exactamente por URL fragment",()=>{
 const link=asLink(project,"https://example.test/studio/index.html");
 assert.ok(link.includes("#tacmag-project="));
 assert.deepEqual(fromHash(new URL(link).hash),project);
 assert.deepEqual(parseReply(link,project),project);
});
test("JSON y Lua se importan sin cambiar fuente ni malla",()=>{
 assert.deepEqual(parseReply("Texto\n```json\n"+JSON.stringify(project)+"\n```",project),project);
 const source='tacmag.light(tacmag.pixel_at(1,0),"#ff0000")';
 assert.deepEqual(parseReply("```lua\n"+source+"\n```",project).app.source,source);
 assert.deepEqual(parseReply(source,project).cells,project.cells);
});
test("Rechaza proyecto inválido y respuesta ambigua, sin descargar enlaces",()=>{
 assert.throws(()=>normalizeProject({...project,cells:[null]}));
 assert.throws(()=>normalizeProject({...project,app:{...app,source:"\0"}}));
 assert.throws(()=>parseReply("```lua\na\n```\n```lua\nb\n```",project));
 assert.throws(()=>fromHash("#tacmag-project=bad!"));
 assert.equal(asLink(makeProject(project.cells,{...app,source:"--"+"a".repeat(15000)}),"https://example.test/studio/"),null);
});
test("Petición contiene API y geometría; fuente original solo al autorizar",()=>{
 const request={idea:"enciende el vecino",cells:project.cells,app};
 assert.match(makePrompt(request),/tacmag.pixel_at/);
 assert.ok(!makePrompt(request).includes("¡Hola!"));
 assert.ok(makePrompt({...request,includeSource:true}).includes("¡Hola!"));
});
