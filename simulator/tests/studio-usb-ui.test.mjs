import test from "node:test";
import assert from "node:assert/strict";
import {makeEngine} from "../studio/engine.mjs";
import {setupUsbUi} from "../studio/usb-ui.mjs";

class Element{
  constructor(){this.disabled=false;this.hidden=false;this.textContent="";this.children=[];}
  replaceChildren(){this.children=[];}
  append(el){this.children.push(el);}
}
test("USB UI: selección explícita, paquete exacto y activación confirmada por separado",async()=>{
  const elements=new Map();const oldDocument=Object.getOwnPropertyDescriptor(globalThis,"document");
  Object.defineProperty(globalThis,"document",{configurable:true,value:{getElementById:id=>{if(!elements.has(id))elements.set(id,new Element());return elements.get(id);},createElement:()=>new Element()}});
  const $=id=>document.getElementById(id);
  const engine=await makeEngine();
  let bytes=engine.run([{x:0,y:0,master:true}],{id:"prueba",name:"Prueba",version:"1.0.0",source:'tacmag.log("ok")'});
  const expected=bytes.slice();
  let approvals=false,connects=0,installs=0,activates=0,active=false,installed=false,changed=false;
  const items=()=>installed?[{id:"prueba",version:"1.0.0",size:expected.length,index:0,active}]:[];
  const connector=async()=>{connects++;return {gateway:3,master:100,transport:"serial",catalog:async()=>items(),
    install:async(data,{onProgress})=>{assert.deepEqual(data,expected);installs++;installed=true;onProgress({sent:data.length,total:data.length});
      const {inspectPackage}=await import("../studio/usb.mjs");return {...await inspectPackage(data),entry:items()[0],catalog:items()};},
    get:async()=>{const copy=expected.slice();if(changed)copy[copy.length-1]^=1;return copy;},
    activate:async()=>{activates++;active=true;return items();},close:async()=>{}};};
  try{
    const ui=setupUsbUi({getTestedPackage:()=>bytes,connector,capabilities:()=>({secureContext:true,serial:true,webusb:false}),confirmAction:()=>approvals});
    assert.equal(connects,0);assert.equal($("usb-install").disabled,true);
    await $("usb-serial").onclick();assert.equal(connects,1);assert.equal($("usb-install").disabled,false);
    await $("usb-install").onclick();assert.equal(installs,0);
    approvals=true;await $("usb-install").onclick();assert.equal(installs,1);assert.equal(activates,0);
    approvals=false;await $("usb-activate").onclick();assert.equal(activates,0);
    approvals=true;await $("usb-activate").onclick();assert.equal(activates,1);
    bytes=null;ui.update();assert.equal($("usb-install").disabled,true);
    bytes=expected;ui.update();await $("usb-install").onclick();changed=true;await $("usb-activate").onclick();assert.equal(activates,1);
  }finally{if(oldDocument)Object.defineProperty(globalThis,"document",oldDocument);else delete globalThis.document;}
});
