import {inspectPackage} from "./usb.mjs";
import {validateApplication} from "./validation.mjs";

// A proposed virtual flash layout, not the allocator of the physical firmware.
export const FLASH={total:280*1024,directory:8*1024,staging:68*1024,sector:4096};
export const CAPACITY=FLASH.total-FLASH.directory-FLASH.staging;
export const STORE_KEY="tacmag-device-v1";
const decoder=new TextDecoder("utf-8",{fatal:true});
const encode=bytes=>btoa(Array.from(bytes,x=>String.fromCharCode(x)).join(""));
const decode=value=>Uint8Array.from(atob(value),x=>x.charCodeAt(0));
export const allocation=size=>Math.ceil(size/FLASH.sector)*FLASH.sector;
export const MENU_COLORS=["#f59e0b","#24aaff","#e84caa","#22c55e","#a78bfa","#ff6038","#eee45b","#06d6c7","#f2f2f2","#e03141","#6085ff","#a3e635","#ff86bc","#b66b23","#7be4ff","#e6a1ff","#94a3b8"];

export async function readPackage(bytes){
  const info=await inspectPackage(bytes);
  const sep=bytes.findIndex((b,i)=>b===10&&bytes[i+1]===10);
  const header=decoder.decode(bytes.subarray(0,sep));
  const len=Number(/manifest-length: (\d+)/.exec(header)[1]);
  const manifest=Object.fromEntries(decoder.decode(bytes.subarray(sep+2,sep+2+len)).trimEnd().split("\n").map(line=>{
    const i=line.indexOf("=");return [line.slice(0,i),line.slice(i+1)];
  }));
  if(manifest.api!=="1"||manifest.entry!=="main.lua"||manifest.capabilities!=="")
    throw Error("El dispositivo virtual admite paquetes Studio v1 sin módulos externos.");
  const app={id:manifest.id,name:manifest.name,version:manifest.version,source:decoder.decode(bytes.subarray(sep+2+len))};
  validateApplication(app);
  return {...info,app,bytes};
}
export function usedBytes(entries){return entries.reduce((sum,e)=>sum+allocation(e.size),0);}
export function createCatalog(storage){
  let state={version:1,selected:null,entries:[]},initialized=false;
  async function load(){
    const raw=storage.getItem(STORE_KEY);
    if(raw===null)return;
    const saved=JSON.parse(raw);
    if(saved.version!==1||!Array.isArray(saved.entries))throw Error("Catálogo virtual no reconocido.");
    const entries=[];
    for(const entry of saved.entries){
      const p=await readPackage(decode(entry.package));
      if(p.sha256!==entry.sha256||entries.some(e=>e.id===p.id))throw Error("Catálogo virtual dañado.");
      entries.push({id:p.id,name:p.app.name,version:p.app.version,size:p.size,sha256:p.sha256,package:entry.package,color:entry.color});
    }
    if(usedBytes(entries)>CAPACITY)throw Error("Catálogo supera la capacidad virtual.");
    state={version:1,selected:entries.some(e=>e.id===saved.selected)?saved.selected:null,entries};
    initialized=true;
  }
  function commit(next){
    // Single localStorage record: if the write throws, the old catalogue stays in use.
    storage.setItem(STORE_KEY,JSON.stringify(next));state=next;initialized=true;
  }
  function snapshot(){return {initialized,selected:state.selected,entries:state.entries.map(({package:_,...e})=>({...e})),used:usedBytes(state.entries),capacity:CAPACITY};}
  async function install(bytes,{replace=false}={}){
    const p=await readPackage(bytes);
    const old=state.entries.find(e=>e.id===p.id);
    if(old&&!replace)throw Error("Ya existe esa aplicación. Confirma la actualización.");
    const color=old?.color||MENU_COLORS.find(c=>!state.entries.some(e=>e.color===c))||MENU_COLORS[state.entries.length%MENU_COLORS.length];
    const entry={id:p.id,name:p.app.name,version:p.app.version,size:p.size,sha256:p.sha256,package:encode(p.bytes),color};
    const entries=old?state.entries.map(e=>e.id===p.id?entry:e):[...state.entries,entry];
    if(usedBytes(entries)>CAPACITY)throw Error("No hay sectores libres suficientes en la memoria virtual.");
    commit({...state,entries});
    return entry.id;
  }
  function select(id){
    if(!state.entries.some(e=>e.id===id))throw Error("Aplicación no instalada.");
    commit({...state,selected:id});
  }
  function remove(id){
    if(!state.entries.some(e=>e.id===id))return;
    commit({...state,selected:state.selected===id?null:state.selected,entries:state.entries.filter(e=>e.id!==id)});
  }
  async function get(id){
    const e=state.entries.find(e=>e.id===id);if(!e)throw Error("Aplicación no instalada.");
    const p=await readPackage(decode(e.package));if(p.sha256!==e.sha256)throw Error("El paquete instalado no coincide con su SHA-256.");
    return p;
  }
  return {load,install,select,remove,get,snapshot};
}
