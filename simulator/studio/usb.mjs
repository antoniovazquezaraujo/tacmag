// Local USB only. Wire compatible with scripts/tacmag_usb.py and TacMag v0.
// No account, server, credentials or automatic device selection.
export const USB_IDS = Object.freeze({vendorId:0x1a86, productId:0xfe0c});
export const OP = Object.freeze({HELLO:1, BEGIN:0x60, DATA:0x61, END:0x62, CANCEL:0x63,
  LIST:0x64, GET:0x65, ACTIVATE:0x66, RESULT:0x67});
const ERRORS=["correcto","petición inválida","ocupado","offset incorrecto","hash incorrecto",
  "paquete o versión inválidos","catálogo lleno","error de flash","no encontrado","error Lua"];
const MAX=66816, MAX_WIRE=66, utf8=new TextEncoder(), decoder=new TextDecoder("utf-8",{fatal:true});
const idPattern=/^[a-z0-9-]{1,31}$/;
const view=b=>new DataView(b.buffer,b.byteOffset,b.byteLength);
const u32=n=>{const b=new Uint8Array(4);view(b).setUint32(0,n,true);return b;};
const read32=(b,i=0)=>view(b).getUint32(i,true);
const concat=(...parts)=>{const b=new Uint8Array(parts.reduce((n,p)=>n+p.length,0));let i=0;
  for(const p of parts){b.set(p,i);i+=p.length;}return b;};
const equal=(a,b)=>a.length===b.length && a.every((v,i)=>v===b[i]);
const hex=b=>Array.from(b,v=>v.toString(16).padStart(2,"0")).join("");
const sha=async b=>new Uint8Array(await globalThis.crypto.subtle.digest("SHA-256",b));
const abortErr=()=>new DOMException("Operación cancelada.","AbortError");
function checkSignal(signal){if(signal?.aborted)throw abortErr();}
function randomId(){let a=new Uint32Array(1);do{globalThis.crypto.getRandomValues(a);}while(!a[0]);return a[0];}
function timeout(message="Sin respuesta del coordinador."){const e=new Error(message);e.name="TimeoutError";return e;}
function deadline(p,ms,signal){
  checkSignal(signal);
  return new Promise((resolve,reject)=>{
    const cancel=()=>finish(reject,abortErr()), t=setTimeout(()=>finish(reject,timeout()),ms);
    function finish(fn,v){clearTimeout(t);signal?.removeEventListener("abort",cancel);fn(v);}
    signal?.addEventListener("abort",cancel,{once:true});
    Promise.resolve(p).then(v=>finish(resolve,v),e=>finish(reject,e));
  });
}
function delay(ms,signal){return deadline(new Promise(r=>setTimeout(r,ms)),ms+100,signal);}

export function crc16(bytes){
  let crc=0xffff;for(const byte of bytes){crc^=byte<<8;for(let i=0;i<8;i++)crc=((crc<<1)^((crc&0x8000)?0x1021:0))&0xffff;}return crc;
}
export function encodeFrame({kind,src=0,dst=0,seq=0,ttl=1,flags=0,payload=new Uint8Array()}){
  if(payload.length>48)throw Error("Trama USB demasiado larga.");
  const raw=new Uint8Array(16+payload.length), d=view(raw);
  raw[0]=flags;raw[1]=kind;d.setUint32(2,src,true);d.setUint32(6,dst,true);
  d.setUint16(10,seq,true);raw[12]=ttl;raw[13]=payload.length;raw.set(payload,14);
  d.setUint16(raw.length-2,crc16(raw.subarray(0,-2)));
  const out=new Uint8Array(raw.length+2);let codeAt=0,j=1,code=1;
  for(const b of raw){if(b===0){out[codeAt]=code;codeAt=j++;code=1;}else{out[j++]=b;code++;}}
  out[codeAt]=code;out[j++]=0;return out.slice(0,j);
}
export function decodeFrame(wire){
  if(wire.length<2||wire.length>MAX_WIRE||wire.at(-1)!==0)return null;
  let raw=[];for(let i=0;i<wire.length-1;){const n=wire[i++];if(!n||i+n-1>wire.length-1)return null;
    for(let k=1;k<n;k++){if(!wire[i])return null;raw.push(wire[i++]);}
    if(n!==255&&i<wire.length-1)raw.push(0);
  }
  raw=Uint8Array.from(raw);
  if(raw.length<16||raw[0]>>4||raw[13]!==raw.length-16||raw[13]>48||
    crc16(raw.subarray(0,-2))!==view(raw).getUint16(raw.length-2))return null;
  return {kind:raw[1],src:read32(raw,2),dst:read32(raw,6),seq:view(raw).getUint16(10,true),
    ttl:raw[12],flags:raw[0]&15,payload:raw.slice(14,-2)};
}

// One persistent reader, so timeouts never start competing USB/serial reads.
// Noise and oversized frames are discarded at the next delimiter.
class Inbox {
  constructor(io){this.io=io;this.frames=[];this.partial=[];this.waiter=null;this.error=null;this.closed=false;this.pump();}
  async pump(){
    try{
      while(!this.closed){
        const bytes=await this.io.read();
        if(bytes===null)throw Error("Se ha desconectado el dispositivo USB.");
        if(this.closed)return;
        for(const byte of bytes){
          if(byte===0){
            if(this.partial!==null){const f=decodeFrame(Uint8Array.from([...this.partial,0]));
              if(f){if(this.waiter){const w=this.waiter;this.waiter=null;w.resolve(f);}
                else{if(this.frames.length>=64)this.frames.shift();this.frames.push(f);}}}
            this.partial=[];
          }else if(this.partial!==null){if(this.partial.length<MAX_WIRE-1)this.partial.push(byte);else this.partial=null;}
        }
      }
    }catch(e){this.fail(e);}
  }
  fail(e){this.error=e;if(this.waiter){const w=this.waiter;this.waiter=null;w.reject(e);}}
  async next(ms,signal){
    checkSignal(signal);
    if(this.error)throw this.error;
    if(this.frames.length)return this.frames.shift();
    let w;
    try{return await deadline(new Promise((resolve,reject)=>{w={resolve,reject};this.waiter=w;}),ms,signal);}
    finally{if(this.waiter===w)this.waiter=null;}
  }
  close(){this.closed=true;this.fail(Error("Conexión USB cerrada."));}
}
export function usbCapabilities(){
  const secureContext=globalThis.isSecureContext===true;
  return {secureContext,serial:secureContext&&!!globalThis.navigator?.serial?.requestPort,
    webusb:secureContext&&!!globalThis.navigator?.usb?.requestDevice};
}

async function serialTransport(nav){
  // Filter matches WCH SimulateCDC descriptor used by TacMag; may also list other WCH CDC devices.
  const port=await nav.serial.requestPort({filters:[{usbVendorId:USB_IDS.vendorId,usbProductId:USB_IDS.productId}]});
  let reader,writer;
  try{
    await port.open({baudRate:115200,dataBits:8,stopBits:1,parity:"none",flowControl:"none"});
    reader=port.readable.getReader();writer=port.writable.getWriter();
  }catch(e){try{reader?.releaseLock();writer?.releaseLock();await port.close();}catch{}throw e;}
  return {
    kind:"serial",
    async read(){const {value,done}=await reader.read();return done?null:value;},
    write:b=>writer.write(b),
    async close(){try{await reader.cancel();}catch{}finally{reader.releaseLock();}
      try{await writer.abort();}catch{}finally{writer.releaseLock();}
      await port.close();}
  };
}

// Experimental Chromium Android path, only the exact WCH SDK CDC descriptor.
// Driver/OS restrictions may prevent claimInterface. No browser workaround.
async function webusbTransport(nav){
  const device=await nav.usb.requestDevice({filters:[USB_IDS]});
  async function close(){
    // close() releases claims and cancels outstanding transfers; do not wait
    // for a pending bulk IN transfer before closing an idle device.
    if(device.opened)await device.close();
  }
  try{
    if(device.vendorId!==USB_IDS.vendorId||device.productId!==USB_IDS.productId)
      throw Error("El dispositivo no coincide con la pasarela CDC WCH.");
    await device.open();
    if(device.configuration?.configurationValue!==1)await device.selectConfiguration(1);
    const ifaces=device.configuration.interfaces,ctrl=ifaces.find(i=>i.interfaceNumber===0),
      data=ifaces.find(i=>i.interfaceNumber===1);
    const c=ctrl?.alternate,d=data?.alternate;
    const endpoint=(direction,number)=>d?.endpoints.find(e=>e.direction===direction&&e.endpointNumber===number&&e.type==="bulk");
    if(ifaces.length!==2||c?.alternateSetting!==0||c.interfaceClass!==2||c.interfaceSubclass!==2||c.interfaceProtocol!==1||
       d?.alternateSetting!==0||d.interfaceClass!==10||!endpoint("out",2)||!endpoint("in",3)||
       endpoint("out",2).packetSize!==64||endpoint("in",3).packetSize!==64)
      throw Error("Descriptor CDC distinto del esperado: no se enviarán datos.");
    await device.claimInterface(0);await device.claimInterface(1);
    const line=await device.controlTransferOut({requestType:"class",recipient:"interface",request:0x20,value:0,index:0},
      Uint8Array.of(0x00,0xc2,0x01,0x00,0,0,8));
    if(line.status!=="ok"||line.bytesWritten!==7)throw Error("No se pudo configurar CDC.");
    const ctl=await device.controlTransferOut({requestType:"class",recipient:"interface",request:0x22,value:3,index:0});
    if(ctl.status!=="ok")throw Error("No se pudo habilitar CDC.");
    return {kind:"webusb",
      async read(){const r=await device.transferIn(3,64);if(r.status!=="ok"||!r.data)throw Error("Error de entrada CDC.");
        return new Uint8Array(r.data.buffer,r.data.byteOffset,r.data.byteLength);},
      async write(b){for(let i=0;i<b.length;i+=64){const part=b.subarray(i,i+64),r=await device.transferOut(2,part);
        if(r.status!=="ok"||r.bytesWritten!==part.length)throw Error("Escritura CDC incompleta.");}},
      close
    };
  }catch(e){try{await close();}catch{}throw Error("WebUSB experimental: "+e.message,{cause:e});}
}

export class UsbProtocolError extends Error {
  constructor(code){super(ERRORS[code]??`Error TacMag ${code}`);this.name="UsbProtocolError";this.code=code;}
}

// Verify the exact bytes from the simulator's compiled package, not source text.
export async function inspectPackage(bytes){
  if(!(bytes instanceof Uint8Array)||!bytes.length||bytes.length>MAX)throw Error("Tamaño del paquete inválido.");
  const sep=bytes.findIndex((b,i)=>b===10&&bytes[i+1]===10);
  if(sep<0||sep>512)throw Error("Cabecera del paquete inválida.");
  const header=decoder.decode(bytes.subarray(0,sep)),m=/^TACMAG-APP 1\nmanifest-length: (\d+)\npayload-length: (\d+)\nsha256: ([0-9a-f]{64})$/.exec(header);
  if(!m)throw Error("Formato de paquete TacMag no reconocido.");
  const manifestLen=Number(m[1]),payloadLen=Number(m[2]),body=bytes.subarray(sep+2);
  if(!Number.isSafeInteger(manifestLen)||manifestLen<1||manifestLen>1024||payloadLen<1||payloadLen>65536||
    manifestLen+payloadLen!==body.length)throw Error("Longitud del manifiesto o código incorrecta.");
  if(hex(await sha(body))!==m[3])throw Error("SHA-256 interior del paquete incorrecto.");
  const manifest=decoder.decode(body.subarray(0,manifestLen)),ids=manifest.split("\n").filter(x=>x.startsWith("id="));
  if(ids.length!==1||!idPattern.test(ids[0].slice(3)))throw Error("ID de la aplicación inválido.");
  return {id:ids[0].slice(3),size:bytes.length,sha256:hex(await sha(bytes))};
}

export class UsbClient {
  constructor(io,{timeoutMs=3000,attempts=4,helloDelayMs=500}={}){
    this.io=io;this.transport=io.kind??"test";this.inbox=new Inbox(io);this.timeoutMs=timeoutMs;
    this.attempts=attempts;this.helloDelayMs=helloDelayMs;this.seq=randomId()&65535;
    this.gateway=0;this.master=0;this.busy=false;this.closed=false;
  }
  async close(){if(this.closed)return;this.closed=true;this.inbox.close();await this.io.close();}
  async send(kind,dst,body,signal){
    if(this.closed)throw Error("Conexión USB cerrada.");
    checkSignal(signal);this.seq=(this.seq+1)&65535;
    // A stalled physical write must not race subsequent requests; invalidate the link.
    try{await deadline(this.io.write(encodeFrame({kind,dst,seq:this.seq,payload:body})),this.timeoutMs,signal);}
    catch(e){this.close().catch(()=>{});throw e;}
  }
  async discover(signal){
    for(let i=0;i<this.attempts;i++){
      await this.send(OP.HELLO,0,new Uint8Array(),signal);
      const end=performance.now()+this.timeoutMs;
      try{while(performance.now()<end){
        const r=await this.inbox.next(Math.max(1,end-performance.now()),signal);
        if(r.kind!==OP.HELLO||r.src===0||r.dst!==0||r.seq!==this.seq||r.payload.length!==4)continue;
        const master=read32(r.payload);
        if(master&&master!==r.src)return {gateway:r.src,master};
        await delay(this.helloDelayMs,signal);break;
      }}catch(e){if(e.name!=="TimeoutError")throw e;}
    }
    throw timeout("No se encontró un coordinador TacMag. Comprueba la malla y la pasarela.");
  }
  async connect(signal){const ids=await this.discover(signal);Object.assign(this,ids);return this;}
  async verify(signal){const ids=await this.discover(signal);
    if(ids.master!==this.master||ids.gateway!==this.gateway)throw Error("Ha cambiado la pasarela o el coordinador. Desconecta, vuelve a elegir y confirma el destino.");}
  async locked(fn,signal){checkSignal(signal);if(this.closed||!this.master)throw Error("No hay conexión TacMag.");
    if(this.busy)throw Error("Ya hay una operación USB en curso.");this.busy=true;
    try{await this.verify(signal);return await fn();}finally{this.busy=false;}}
  async exchange(kind,body=new Uint8Array(),sid=u32(randomId()),signal,attempts=this.attempts){
    const payload=concat(sid,body);
    for(let i=0;i<attempts;i++){
      await this.send(kind,this.master,payload,signal);
      const end=performance.now()+this.timeoutMs;
      try{while(performance.now()<end){
        const r=await this.inbox.next(Math.max(1,end-performance.now()),signal),d=r.payload;
        if(r.kind!==OP.RESULT||r.src!==this.master||r.dst!==this.gateway||d.length<6||
           !equal(d.subarray(0,4),sid)||d[4]!==kind)continue;
        if(d[5]){if(kind===OP.LIST&&d[5]===8)return null;throw new UsbProtocolError(d[5]);}
        const result=d.slice(6);
        if(kind===OP.DATA&&(result.length!==4||read32(result)!==read32(body)+body.length-4))continue;
        return result;
      }}catch(e){if(e.name!=="TimeoutError")throw e;}
    }throw timeout();
  }
  async list(signal){
    const entries=[];
    for(let i=0;i<3;i++){
      const b=await this.exchange(OP.LIST,Uint8Array.of(i),undefined,signal);
      if(b===null)break;
      if(b.length<12||b.length>42||b[0]>1)throw Error("Catálogo: respuesta inválida.");
      const size=read32(b,1),id=decoder.decode(b.subarray(11)),version=[5,7,9].map(p=>view(b).getUint16(p,true)).join(".");
      if(!idPattern.test(id)||!size||size>MAX||entries.some(e=>e.id===id)||b[0]&&entries.some(e=>e.active))
        throw Error("Catálogo: metadatos inválidos.");
      entries.push({index:i,id,version,size,active:!!b[0]});
    }return entries;
  }
  catalog({signal}={}){return this.locked(()=>this.list(signal),signal);}
  async meta(index,signal){
    if(!Number.isInteger(index)||index<0||index>=3)throw Error("Índice de aplicación inválido.");
    const b=await this.exchange(OP.GET,concat(Uint8Array.of(index),u32(0xffffffff)),undefined,signal);
    if(b.length!==36||!read32(b)||read32(b)>MAX)throw Error("Metadatos del programa inválidos.");
    return {size:read32(b),digest:b.slice(4)};
  }
  get(index,{signal}={}){
    return this.locked(async()=>{
      const {size,digest}=await this.meta(index,signal),out=new Uint8Array(size);
      for(let pos=0;pos<size;){
        const b=await this.exchange(OP.GET,concat(Uint8Array.of(index),u32(pos)),undefined,signal);
        if(b.length<=4||b.length>42||read32(b)!==pos||b.length-4>size-pos)throw Error("Fragmento incorrecto.");
        out.set(b.subarray(4),pos);pos+=b.length-4;
      }if(!equal(await sha(out),digest))throw Error("SHA-256 de descarga incorrecto.");return out;
    },signal);
  }
  install(bytes,{signal,onProgress=()=>{},allowActiveUpdate=false}={}){
    // Snapshot the exact tested bytes; editor/worker cannot mutate them mid-transfer.
    if(!(bytes instanceof Uint8Array))return Promise.reject(Error("Usa el paquete probado, no texto Lua."));
    const data=bytes.slice();
    return this.locked(async()=>{
      const info=await inspectPackage(data), before=await this.list(signal);
      if(before.some(e=>e.id===info.id&&e.active)&&allowActiveUpdate!==true)
        throw Error("La aplicación ya está activa: actualizarla la reiniciaría. Elige otro ID o confirma expresamente la actualización activa.");
      // Reconfirm the coordinator after listing, before any write.
      await this.verify(signal);
      const sid=u32(randomId()),digest=await sha(data);let began=false,endSent=false;
      try{
        began=true;const ack=await this.exchange(OP.BEGIN,concat(u32(data.length),digest),sid,signal);
        if(ack.length!==4||read32(ack)!==0)throw Error("BEGIN no confirmó offset cero.");
        onProgress({sent:0,total:data.length});
        for(let i=0;i<data.length;i+=40){
          const chunk=data.subarray(i,i+40);
          await this.exchange(OP.DATA,concat(u32(i),chunk),sid,signal);
          onProgress({sent:i+chunk.length,total:data.length});
        }
        checkSignal(signal);endSent=true;
        const end=await this.exchange(OP.END,new Uint8Array(),sid,signal);
        if(end.length)throw Error("END: respuesta inválida.");
        await this.verify(signal);
        const catalog=await this.list(signal),entry=catalog.find(e=>e.id===info.id);
        if(!entry||entry.size!==data.length)throw Error("No se pudo verificar el programa instalado.");
        const meta=await this.meta(entry.index,signal);
        if(meta.size!==data.length||!equal(meta.digest,digest))throw Error("El SHA-256 instalado no coincide.");
        return {...info,entry,catalog};
      }catch(e){
        // BEGIN can succeed even if its response was lost. Best effort cancel,
        // without using the cancelled signal. If link died firmware expires in 15 s.
        if(began&&!this.closed){try{await this.exchange(OP.CANCEL,new Uint8Array(),sid,undefined,1);}catch{}}
        if(endSent){const uncertain=Error("No se pudo confirmar el resultado final. La instalación puede haberse completado; vuelve a consultar el catálogo. "+e.message,{cause:e});uncertain.name=e.name;throw uncertain;}
        throw e;
      }
    },signal);
  }
  activate(id,{signal}={}){
    return this.locked(async()=>{
      if(!idPattern.test(id))throw Error("ID inválido.");
      if(!(await this.list(signal)).some(e=>e.id===id))throw Error("Aplicación no instalada.");
      await this.verify(signal);
      try{
        const b=await this.exchange(OP.ACTIVATE,utf8.encode(id),undefined,signal);
        if(b.length)throw Error("Respuesta de activación inválida.");
        await this.verify(signal);
        const catalog=await this.list(signal);
        if(!catalog.some(e=>e.id===id&&e.active))throw Error("Activación no confirmada.");
        return catalog;
      }catch(e){
        if(e instanceof UsbProtocolError)throw e;
        const uncertain=Error("No se pudo confirmar la activación; puede haberse completado. Vuelve a consultar el catálogo. "+e.message,{cause:e});
        uncertain.name=e.name;throw uncertain;
      }
    },signal);
  }
}

// Explicit user gesture only, never getPorts/getDevices or automatic reconnection.
export async function connectUsb({transport="serial",signal}={}){
  checkSignal(signal);
  const caps=usbCapabilities();
  if(!caps.secureContext)throw Error("USB requiere una página HTTPS o localhost.");
  if(!["serial","webusb"].includes(transport)||!caps[transport])throw Error("Este navegador no ofrece el transporte USB seleccionado.");
  const io=await (transport==="serial"?serialTransport(globalThis.navigator):webusbTransport(globalThis.navigator));
  const client=new UsbClient(io);
  try{return await client.connect(signal);}catch(e){await client.close().catch(()=>{});throw e;}
}
