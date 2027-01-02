import test from "node:test";
import assert from "node:assert/strict";
import {spawn} from "node:child_process";
import {Readable,Writable} from "node:stream";
import {existsSync} from "node:fs";
import {makeEngine} from "../studio/engine.mjs";
import {UsbClient,OP,encodeFrame,decodeFrame,crc16,inspectPackage,connectUsb,USB_IDS,usbCapabilities} from "../studio/usb.mjs";
const enc=new TextEncoder(),hex=b=>Buffer.from(b).toString("hex");
const u32=n=>{let b=Buffer.alloc(4);b.writeUInt32LE(n);return b;};
const sha=async data=>new Uint8Array(await crypto.subtle.digest("SHA-256",data));
const packageOf=async(id="demo",version="1.0.0")=>{
  const code=enc.encode("tacmag.log('USB local')");
  const manifest=enc.encode(`id=${id}\nversion=${version}\napi=1\nentry=main.lua\n`);
  const body=Buffer.concat([manifest,code]);
  return Uint8Array.from(Buffer.concat([enc.encode(`TACMAG-APP 1\nmanifest-length: ${manifest.length}\npayload-length: ${code.length}\nsha256: ${hex(await sha(body))}\n\n`),body]));
};
class Fake {
  kind="test"; frames=[]; waiting=[]; writes=[]; gateway=3; master=100; apps=[]; session=null; closed=false;
  loseDataAck=false; wrongDataAck=false; injectForeign=false; ignoreHello=false; failCode=null;
  read(){return this.frames.length?Promise.resolve(this.frames.shift()):new Promise(resolve=>this.waiting.push(resolve));}
  push(b){if(this.waiting.length)this.waiting.shift()(b);else this.frames.push(b);}
  reply(f,payload,src=this.master,dst=this.gateway){
    const wire=encodeFrame({kind:OP.RESULT,src,dst,seq:22,payload});
    // Exercise fragmented reads, as actual CDC uses packets <64.
    this.push(wire.subarray(0,7));this.push(wire.subarray(7));
  }
  async write(bytes){
    const f=decodeFrame(bytes);assert.ok(f,"valid frame");this.writes.push(f);
    if(f.kind===OP.HELLO){
      assert.equal(f.dst,0);if(this.ignoreHello)return;
      this.push(encodeFrame({kind:OP.HELLO,src:this.gateway,dst:0,seq:f.seq,payload:u32(this.master)}));return;
    }
    assert.equal(f.dst,this.master);
    const sid=f.payload.subarray(0,4),body=Buffer.from(f.payload.subarray(4));
    let code=0,out=new Uint8Array();
    if(this.failCode&&f.kind===this.failCode.kind)code=this.failCode.code;
    else switch(f.kind){
      case OP.BEGIN:
        this.session={size:body.readUInt32LE(),digest:body.subarray(4),data:Buffer.alloc(body.readUInt32LE()),received:0};
        out=u32(0);break;
      case OP.DATA:{
        const pos=body.readUInt32LE(),chunk=body.subarray(4),s=this.session;
        if(pos===s.received){chunk.copy(s.data,pos);s.received+=chunk.length;}
        else assert.deepEqual(s.data.subarray(pos,pos+chunk.length),chunk);
        out=u32(s.received);
        if(this.loseDataAck){this.loseDataAck=false;return;}
        if(this.wrongDataAck){this.wrongDataAck=false;this.reply(f,Buffer.concat([sid,Uint8Array.of(f.kind,0),u32(0)]));}
        break;}
      case OP.END:{
        const s=this.session;assert.equal(s.received,s.size);assert.equal(hex(await sha(s.data)),hex(s.digest));
        const meta=await inspectPackage(s.data);const existing=this.apps.find(a=>a.id===meta.id);
        const app={id:meta.id,data:s.data,active:existing?.active??false};
        if(existing)this.apps[this.apps.indexOf(existing)]=app;else this.apps.push(app);
        this.session=null;break;}
      case OP.CANCEL:this.session=null;break;
      case OP.LIST:{
        const a=this.apps[body[0]];if(!a){code=8;break;}
        const info=Buffer.alloc(11);info[0]=Number(a.active);info.writeUInt32LE(a.data.length,1);info.writeUInt16LE(1,5);
        out=Buffer.concat([info,enc.encode(a.id)]);break;}
      case OP.GET:{
        const a=this.apps[body[0]],pos=body.readUInt32LE(1);
        if(!a){code=8;break;}out=pos===0xffffffff?Buffer.concat([u32(a.data.length),await sha(a.data)]):
          Buffer.concat([u32(pos),a.data.subarray(pos,pos+38)]);break;}
      case OP.ACTIVATE:
        for(const a of this.apps)a.active=a.id===body.toString();break;
      default:assert.fail("unknown request");
    }
    const p=Buffer.concat([sid,Uint8Array.of(f.kind,code),out]);
    if(this.injectForeign){this.injectForeign=false;this.reply(f,p,this.master+1);this.reply(f,Buffer.concat([u32(256),p.subarray(4)]));}
    this.reply(f,p);
  }
  async close(){this.closed=true;for(const w of this.waiting.splice(0))w(null);}
}
async function client(fake=new Fake()){return new UsbClient(fake,{timeoutMs:100,attempts:2,helloDelayMs:0}).connect();}
test("wire CRC/COBS interoperable golden Python vector and noise/oversize validation",()=>{
  assert.equal(crc16(enc.encode("123456789")),0x29b1);
  assert.equal(hex(encodeFrame({kind:1,seq:1})), "010201010101010101010201020103a98c00");
  const frame={kind:OP.DATA,src:3,dst:100,seq:123,flags:1,ttl:32,payload:Uint8Array.from({length:48},(_,i)=>i)};
  const b=encodeFrame(frame);assert.equal(b.length,66);assert.deepEqual(decodeFrame(b),frame);
  b[8]^=1;assert.equal(decodeFrame(b),null);assert.equal(decodeFrame(new Uint8Array(67)),null);
});
test("Studio wasm exact package, retry same session with new sequence, foreign reply, wrong offset; no auto activation",async()=>{
  const io=new Fake(),c=await client(io);try{
    assert.deepEqual(await c.catalog(),[]);io.loseDataAck=true;io.wrongDataAck=true;io.injectForeign=true;
    const engine=await makeEngine();
    const bytes=engine.run([{x:0,y:0,master:true}],{id:"studio-demo",name:"Studio",version:"1.0.0",source:"tacmag.log('USB local')"});
    const progress=[];const installed=await c.install(bytes,{onProgress:p=>progress.push(p.sent)});
    assert.equal(installed.id,"studio-demo");assert.equal(installed.entry.active,false);
    assert.deepEqual(await c.get(0),bytes);
    assert.equal(progress[0],0);assert.equal(progress.at(-1),bytes.length);
    const data=io.writes.filter(f=>f.kind===OP.DATA);assert.ok(data.length>1);
    assert.deepEqual(data[0].payload,data[1].payload);assert.notEqual(data[0].seq,data[1].seq);
    assert.ok(!io.writes.some(f=>f.kind===OP.ACTIVATE));
    assert.equal((await c.activate(installed.id))[0].active,true);
    await assert.rejects(c.install(bytes),/activa/);
    const before=io.writes.filter(f=>f.kind===OP.BEGIN).length;
    await c.install(bytes,{allowActiveUpdate:true});
    assert.equal(io.writes.filter(f=>f.kind===OP.BEGIN).length,before+1);
  }finally{await c.close();}
});
test("Cancellation cancels session and does not issue END or ACTIVATE",async()=>{
  const io=new Fake(),c=await client(io),a=new AbortController();
  try{
    await assert.rejects(c.install(await packageOf(),{signal:a.signal,onProgress:({sent})=>{if(sent)a.abort();}}),{name:"AbortError"});
    assert.ok(io.writes.some(f=>f.kind===OP.CANCEL));assert.ok(!io.writes.some(f=>f.kind===OP.END));
    assert.deepEqual(await c.catalog(),[]);
  }finally{await c.close();}
});
test("Loss of coordinator, bad hash, status and timeout do not silently install",async()=>{
  const io=new Fake(),c=await client(io);try{
    const b=await packageOf();b[b.length-1]^=1;
    await assert.rejects(c.install(b),/SHA-256/);assert.ok(!io.writes.some(f=>f.kind===OP.BEGIN));
    io.master=101;await assert.rejects(c.catalog(),/cambiado/);io.master=100;
    io.failCode={kind:OP.BEGIN,code:2};
    await assert.rejects(c.install(await packageOf()),/ocupado/);
    io.failCode=null;io.ignoreHello=true;await assert.rejects(c.catalog(),{name:"TimeoutError"});
  }finally{await c.close();}
});
test("Abort before chooser; feature detection",async()=>{
  const a=new AbortController();a.abort();await assert.rejects(connectUsb({signal:a.signal}),{name:"AbortError"});
  assert.equal(typeof usbCapabilities().serial,"boolean");
});
const exe=new URL("../../firmware/host-lua/test_usb_mesh",import.meta.url);
test("Web Serial entrypoint → compiled firmware, mesh, real Lua package and readback SHA",{skip:!existsSync(exe)},async()=>{
  const child=spawn(exe.pathname,["--stdio"],{stdio:["pipe","pipe","inherit"]});
  const oldNav=Object.getOwnPropertyDescriptor(globalThis,"navigator"),oldSecure=Object.getOwnPropertyDescriptor(globalThis,"isSecureContext");
  const port={async open(opts){assert.equal(opts.baudRate,115200);this.readable=Readable.toWeb(child.stdout);this.writable=Writable.toWeb(child.stdin);},
    async close(){if(!child.stdin.destroyed)child.stdin.end();}};
  Object.defineProperty(globalThis,"navigator",{configurable:true,value:{serial:{async requestPort(options){
    assert.deepEqual(options,{filters:[{usbVendorId:USB_IDS.vendorId,usbProductId:USB_IDS.productId}]});return port;}}}});
  Object.defineProperty(globalThis,"isSecureContext",{configurable:true,value:true});
  let c;
  try{
    c=await connectUsb({transport:"serial"});
    assert.equal(c.gateway,3);assert.equal(c.master,100);assert.deepEqual(await c.catalog(),[]);
    const engine=await makeEngine();
    const b=engine.run([{x:0,y:0,master:true}],{id:"usb-wasm",name:"USB",version:"1.2.3",source:"tacmag.log('por USB')"});
    const installed=await c.install(b);
    assert.equal(installed.entry.active,false);assert.equal(installed.entry.version,"1.2.3");
    assert.deepEqual(await c.get(0),b);
    assert.equal((await c.activate("usb-wasm"))[0].active,true);
    await assert.rejects(c.install(b),/activa/);
  }finally{
    await c?.close().catch(()=>{});child.kill();
    if(oldNav)Object.defineProperty(globalThis,"navigator",oldNav);else delete globalThis.navigator;
    if(oldSecure)Object.defineProperty(globalThis,"isSecureContext",oldSecure);else delete globalThis.isSecureContext;
  }
});
test("WebUSB entrypoint validates exact CDC interfaces, controls and endpoint packet splitting",async()=>{
  const io=new Fake(),calls=[],oldNav=Object.getOwnPropertyDescriptor(globalThis,"navigator"),
    oldSecure=Object.getOwnPropertyDescriptor(globalThis,"isSecureContext");
  let incoming=[];
  const device={...USB_IDS,opened:false,configuration:null,
    async open(){this.opened=true;calls.push("open");},
    async selectConfiguration(n){assert.equal(n,1);this.configuration={configurationValue:1,interfaces:[
      {interfaceNumber:0,alternate:{alternateSetting:0,interfaceClass:2,interfaceSubclass:2,interfaceProtocol:1,endpoints:[]}},
      {interfaceNumber:1,alternate:{alternateSetting:0,interfaceClass:10,endpoints:[
        {endpointNumber:2,direction:"out",type:"bulk",packetSize:64},
        {endpointNumber:3,direction:"in",type:"bulk",packetSize:64}]}}]};},
    async claimInterface(n){calls.push(n);},
    async controlTransferOut(setup,b){assert.equal(setup.index,0);calls.push(setup.request);
      if(b)assert.deepEqual([...b],[0,194,1,0,0,0,8]);return{status:"ok",bytesWritten:b?.length??0};},
    async transferIn(ep,size){assert.equal(ep,3);assert.equal(size,64);const b=await io.read();
      if(b===null)throw Error("closed");return{status:"ok",data:new DataView(b.buffer,b.byteOffset,b.byteLength)};},
    async transferOut(ep,b){assert.equal(ep,2);assert.ok(b.length<=64);incoming.push(...b);
      if(incoming.at(-1)===0){await io.write(Uint8Array.from(incoming));incoming=[];}
      if(b.length===64)calls.push("64-byte packet");return{status:"ok",bytesWritten:b.length};},
    async close(){this.opened=false;await io.close();}
  };
  Object.defineProperty(globalThis,"navigator",{configurable:true,value:{usb:{async requestDevice(options){
    assert.deepEqual(options,{filters:[USB_IDS]});return device;}}}});
  Object.defineProperty(globalThis,"isSecureContext",{configurable:true,value:true});
  let c;try{
    c=await connectUsb({transport:"webusb"});
    assert.equal(c.transport,"webusb");assert.equal(c.master,100);
    const b=await packageOf();assert.equal((await c.install(b)).entry.active,false);
    assert.deepEqual(await c.get(0),b);
    assert.ok(calls.includes("64-byte packet"));assert.deepEqual(calls.slice(0,5),["open",0,1,0x20,0x22]);
    await c.close();
    device.configuration.interfaces[1].alternate.endpoints[0].endpointNumber=5;
    const writes=io.writes.length;
    await assert.rejects(connectUsb({transport:"webusb"}),/Descriptor CDC distinto/);
    assert.equal(io.writes.length,writes);
  }finally{
    await c?.close().catch(()=>{});
    if(oldNav)Object.defineProperty(globalThis,"navigator",oldNav);else delete globalThis.navigator;
    if(oldSecure)Object.defineProperty(globalThis,"isSecureContext",oldSecure);else delete globalThis.isSecureContext;
  }
});
