import {connectUsb,usbCapabilities,inspectPackage} from "./usb.mjs";

// UI cannot select, install or activate a device without explicit user action.
export function setupUsbUi({getTestedPackage,connector=connectUsb,capabilities=usbCapabilities,confirmAction=message=>window.confirm(message)}){
  const $=id=>document.getElementById(id);
  const caps=capabilities();
  let client=null,busy=false,controller=null,installed=null;
  function showError(text){$("usb-error").hidden=!text;$("usb-error").textContent=text||"";}
  function catalog(list){
    const c=$("usb-catalog");c.replaceChildren();
    for(const entry of list){const li=document.createElement("li");li.textContent=`${entry.id} · v${entry.version} · ${entry.size} bytes${entry.active?" · ACTIVA":""}`;c.append(li);}
    if(!list.length){const li=document.createElement("li");li.textContent="Catálogo vacío.";c.append(li);}
    if(installed&&!list.some(e=>e.id===installed.id&&e.size===installed.size))installed=null;
  }
  function update(){
    $("usb-serial").disabled=busy||!!client||!caps.serial;
    $("usb-webusb").disabled=busy||!!client||!caps.webusb;
    $("usb-cancel").disabled=!busy;
    $("usb-disconnect").disabled=busy||!client;
    $("usb-refresh").disabled=busy||!client;
    $("usb-install").disabled=busy||!client||!getTestedPackage();
    $("usb-activate").disabled=busy||!client||!installed;
    $("usb-connected").hidden=!client;
  }
  $("usb-caps").textContent=!caps.secureContext?"Se necesita HTTPS o localhost.":
    [caps.serial?"Web Serial disponible":null,caps.webusb?"WebUSB disponible (experimental)":null].filter(Boolean).join(" · ")||
    "Este navegador no ofrece acceso USB directo. Puedes descargar el paquete e instalarlo desde un PC.";
  async function operation(fn){
    if(busy)return;busy=true;controller=new AbortController();showError("");update();
    try{await fn(controller.signal);}
    catch(e){showError(e.message||"Operación USB fallida.");$("usb-status").textContent="No se confirmó la operación USB.";installed=null;}
    finally{busy=false;controller=null;update();}
  }
  async function connect(transport){
    await operation(async signal=>{
      $("usb-status").textContent="Selecciona la pasarela USB…";
      // The chooser is invoked synchronously by the user gesture.
      client=await connector({transport,signal});
      installed=null;$("usb-result").textContent="";
      $("usb-target").textContent=`Pasarela ${client.gateway} · maestro ${client.master} · ${client.transport}`;
      $("usb-status").textContent="Pasarela y coordinador detectados.";
      catalog(await client.catalog({signal}));
    });
  }
  $("usb-serial").onclick=()=>connect("serial");
  $("usb-webusb").onclick=()=>connect("webusb");
  $("usb-cancel").onclick=()=>controller?.abort();
  $("usb-disconnect").onclick=()=>operation(async()=>{
    const old=client;client=null;installed=null;await old?.close();
    $("usb-status").textContent="Desconectado.";$("usb-result").textContent="";
  });
  $("usb-refresh").onclick=()=>operation(async signal=>{
    installed=null;catalog(await client.catalog({signal}));$("usb-status").textContent="Catálogo actualizado.";
    $("usb-result").textContent="Para activar un paquete nuevo, vuelve a enviarlo y verifica su hash.";
  });
  $("usb-install").onclick=()=>operation(async signal=>{
    const snapshot=getTestedPackage()?.slice();if(!snapshot)throw Error("Ejecuta primero esta versión en Studio.");
    const info=await inspectPackage(snapshot);
    if(!confirmAction(`Enviar «${info.id}» (${info.size} bytes, SHA-256 ${info.sha256}) al maestro ${client.master}, pasarela ${client.gateway}? Confirma que has probado el programa y que este es tu equipo. No se activará automáticamente. Si ya está activa, la actualización se bloqueará.`))return;
    installed=null;$("usb-result").textContent="";$("usb-progress").hidden=false;
    $("usb-progress").max=info.size;$("usb-progress").value=0;
    $("usb-status").textContent="Enviando el paquete exacto…";
    const result=await client.install(snapshot,{signal,onProgress:({sent,total})=>{
      $("usb-progress").max=total;$("usb-progress").value=sent;
      $("usb-status").textContent=`Enviados ${sent} de ${total} bytes…`;
    }});
    catalog(result.catalog);installed={id:result.id,size:result.size,sha256:result.sha256};
    $("usb-status").textContent="Instalación verificada con SHA-256.";
    $("usb-result").textContent=`${result.id} · ${result.entry.version} · SHA-256 ${result.sha256}. Puedes activarla por separado.`;
  });
  $("usb-activate").onclick=()=>operation(async signal=>{
    if(!installed)throw Error("Instala y verifica primero el paquete.");
    const app=installed;
    if(!confirmAction(`Activar «${app.id}» en el maestro ${client.master}? Sustituirá la aplicación que se está ejecutando.`))return;
    // Before activating, re-read exact bytes to detect another client replacing
    // the same app while the user was reviewing the result.
    const list=await client.catalog({signal}),entry=list.find(e=>e.id===app.id);
    if(!entry)throw Error("La aplicación ya no está en el catálogo.");
    const verified=await inspectPackage(await client.get(entry.index,{signal}));
    if(verified.sha256!==app.sha256)throw Error("El paquete instalado ha cambiado; no se activará.");
    catalog(await client.activate(app.id,{signal}));installed=null;
    $("usb-status").textContent="Aplicación activa confirmada en el catálogo.";
    $("usb-result").textContent=`«${app.id}» está activa en maestro ${client.master}.`;
  });
  update();
  return {update};
}
