import {validateApplication,validateLayout} from "./validation.mjs";

export const PROJECT_FORMAT="tacmag-project";
export const PROJECT_VERSION=1;
export const MAX_LINK_CHARS=12000;
const encoder=new TextEncoder(),decoder=new TextDecoder("utf-8",{fatal:true});

export function normalizeProject(value){
  if(!value||value.format!==PROJECT_FORMAT||value.version!==PROJECT_VERSION)
    throw Error("El proyecto debe indicar formato tacmag-project, versión 1.");
  const cells=validateLayout(value.cells).map(({x,y,master})=>({x,y,master}));
  const {id,name,version,source}=value.app||{};
  validateApplication({id,name,version,source});
  return {format:PROJECT_FORMAT,version:PROJECT_VERSION,cells,app:{id,name,version,source}};
}
export function makeProject(cells,app){return normalizeProject({format:PROJECT_FORMAT,version:PROJECT_VERSION,cells,app});}

export function asLink(project,studioUrl){
  const normalized=normalizeProject(project);
  const bytes=encoder.encode(JSON.stringify(normalized));
  let ascii="";for(const x of bytes)ascii+=String.fromCharCode(x);
  const encoded=btoa(ascii).replace(/\+/g,"-").replace(/\//g,"_").replace(/=+$/g,"");
  const url=new URL(studioUrl);
  if(!["https:","http:"].includes(url.protocol))throw Error("Dirección de Studio inválida.");
  url.hash="tacmag-project="+encoded;
  return url.href.length<=MAX_LINK_CHARS?url.href:null;
}
export function fromHash(hash){
  const encoded=hash.replace(/^#tacmag-project=/,"");
  if(encoded===hash||!encoded||encoded.length>MAX_LINK_CHARS||!/^[a-zA-Z0-9_-]+$/.test(encoded))
    throw Error("Enlace TacMag inválido o demasiado largo.");
  const data=atob(encoded.replace(/-/g,"+").replace(/_/g,"/"));
  return normalizeProject(JSON.parse(decoder.decode(Uint8Array.from(data,c=>c.charCodeAt(0)))));
}
export function parseReply(text,current){
  const raw=text.trim();
  if(!raw||encoder.encode(raw).length>300000)throw Error("Respuesta vacía o demasiado larga.");
  if(raw.startsWith("#tacmag-project="))return fromHash(raw);
  if(raw.startsWith("{"))return normalizeProject(JSON.parse(raw));
  // Accept one fenced Lua or JSON block (including an explanation around it).
  const blocks=[...raw.matchAll(/```(json|lua)?[ \t]*\r?\n([\s\S]*?)\r?\n?```/gi)];
  if(blocks.length>1)throw Error("Hay varios bloques. Copia solo el programa o el JSON TacMag.");
  if(blocks.length===1){
    const type=(blocks[0][1]||"").toLowerCase(),body=blocks[0][2].trim();
    if(type==="json"||body.startsWith("{"))return normalizeProject(JSON.parse(body));
    return makeProject(current.cells,{...current.app,source:body});
  }
  const links=[...raw.matchAll(/https?:\/\/[^\s()<>]+#tacmag-project=[a-zA-Z0-9_-]+/g)];
  if(links.length>1)throw Error("Hay varios enlaces de proyecto. Pega solo uno.");
  if(links.length===1)return fromHash(new URL(links[0][0]).hash);
  // Plain Lua is accepted but never executed automatically; the real engine
  // checks syntax after the user applies and presses Run.
  if(raw.length>65536)throw Error("El Lua supera 64 KiB.");
  return makeProject(current.cells,{...current.app,source:raw});
}
