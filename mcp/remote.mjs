import {makeProject,asLink} from "../simulator/studio/project.mjs";

const cell={type:"object",properties:{x:{type:"integer",minimum:0,maximum:7},y:{type:"integer",minimum:0,maximum:7},master:{type:"boolean"}},required:["x","y","master"],additionalProperties:false};
const app={type:"object",properties:{id:{type:"string",pattern:"^[a-z0-9-]{1,31}$"},name:{type:"string",maxLength:47},version:{type:"string",pattern:"^[0-9]{1,4}\\.[0-9]{1,4}\\.[0-9]{1,4}$"},source:{type:"string",minLength:1,maxLength:65536}},required:["id","name","version","source"],additionalProperties:false};
export const REMOTE_TOOLS=[
  {name:"tacmag_api",description:"Consulta la API normativa Lua real de TacMag, antes de escribir una aplicación.",inputSchema:{type:"object",properties:{},additionalProperties:false}},
  {name:"tacmag_examples",description:"Lista ejemplos y geometrías de aplicaciones reales.",inputSchema:{type:"object",properties:{},additionalProperties:false}},
  {name:"tacmag_example",description:"Obtiene el código Lua completo y la malla de un ejemplo.",inputSchema:{type:"object",properties:{id:{type:"string"}},required:["id"],additionalProperties:false}},
  {name:"tacmag_project",description:"Prepara un proyecto Lua para abrir en el Studio del usuario. Devuelve un enlace clicable; si rebasa el límite, devuelve JSON para pegar/importar. No ejecuta ni instala el código. Dile al usuario que revise la importación y ejecute en Studio.",inputSchema:{type:"object",properties:{cells:{type:"array",minItems:1,maxItems:64,items:cell,description:"Posiciones de rejilla 0..7, exactamente un maestro. Lua usa coordenadas relativas a la forma descubierta."},app},required:["cells","app"],additionalProperties:false}}
];
const textResult=(text,isError=false)=>({content:[{type:"text",text}],...(isError?{isError:true}:{})});
function htmlEscape(s){return String(s).replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));}
function landing(studioUrl){const href=htmlEscape(studioUrl);return `<!doctype html><html lang="es"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>TacMag MCP</title><style>body{background:#0b1017;color:#eef5fb;font:17px/1.6 system-ui,sans-serif;max-width:760px;margin:auto;padding:24px}h1{font-size:clamp(30px,7vw,50px);line-height:1.05}a{color:#66e8cf}section{border:1px solid #2d3f51;background:#131c26;border-radius:16px;padding:20px;margin:20px 0}code{color:#66e8cf;overflow-wrap:anywhere}button{background:#66e8cf;color:#08231d;padding:12px;border:0;border-radius:8px;font:inherit}</style><p>TACMAG · CONECTOR MCP</p><h1>Tu IA. Tus aplicaciones.</h1><p>TacMag no llama a modelos ni usa claves de proveedor. Conecta el MCP desde un cliente compatible con tu propia cuenta.</p><section><h2>En ChatGPT</h2><ol><li>Conecta la app privada TacMag MCP desde el catálogo de aplicaciones o plugins personales, si tu cliente lo admite.</li><li>Pídele: «Crea una aplicación TacMag: quiero que al pulsar el píxel izquierdo parpadee el derecho en azul. Genera un enlace para Studio».</li><li>Abre el enlace que te devuelva, revisa el contenido y pulsa Importar al editor. Después pulsa Ejecutar Lua.</li></ol><p>El conector genera el proyecto; la simulación real sucede en tu navegador. No instala nada en hardware.</p></section><section><h2>Con cualquier otra IA</h2><p>Abre Studio, escribe o dicta tu idea, copia la petición para tu asistente y pega después el Lua o JSON. No necesita instalar el conector.</p><p><a href="${href}">Abrir TacMag Studio</a></p></section><p>El servidor es privado y sin almacenamiento de tus proyectos. Los enlaces contienen el propio código en su fragmento; no los compartas si tu aplicación es privada.</p></html>`;}
export function createRemoteHandler({studioUrl,apiText,examples}){
  // The Sites gateway authenticates the MCP caller. There is no account data,
  // remote inference, file storage, or hardware access in these stateless tools.
  const allowed=new URL(studioUrl);
  if(!["https:","http:"].includes(allowed.protocol))throw Error("Invalid Studio URL");
  function invoke(name,args={}){
    if(name==="tacmag_api")return textResult(apiText);
    if(name==="tacmag_examples")return textResult(JSON.stringify(examples.map(({id,name,description,cells})=>({id,name,description,cells}))));
    if(name==="tacmag_example"){
      const e=examples.find(x=>x.id===args.id);if(!e)throw Error("Ejemplo inexistente.");
      return textResult(JSON.stringify(makeProject(e.cells,e.app)));
    }
    if(name==="tacmag_project"){
      const project=makeProject(args.cells,args.app);
      const url=asLink(project,studioUrl);
      if(url)return textResult("Proyecto listo para revisar en Studio, no ejecutado ni instalado. Devuelve al usuario este enlace clicable y pídele que revise e importe el código, luego pulse Ejecutar Lua:\n["+project.app.name.replace(/[\[\]]/g,"")+"]("+url+")");
      return textResult("El proyecto es demasiado grande para un enlace; copia el JSON completo en Studio (> Diseña con tu propia IA > Trae el resultado). No está ejecutado ni instalado.\n"+JSON.stringify(project));
    }
    throw Error("Herramienta desconocida.");
  }
  const headers={"content-type":"application/json; charset=utf-8","cache-control":"no-store"};
  const response=(id,result,error)=>new Response(JSON.stringify({jsonrpc:"2.0",id,...(error?{error}:{result})}),{headers});
  return {async fetch(request){
    const u=new URL(request.url);
    if(u.pathname==="/" && request.method==="GET")return new Response(landing(studioUrl),{headers:{"content-type":"text/html; charset=utf-8","cache-control":"no-store"}});
    if(u.pathname!=="/mcp")return new Response("No encontrado",{status:404});
    if(request.method!=="POST")return new Response("Solo POST",{status:405,headers:{allow:"POST"}});
    let msg;try{
      const raw=await request.text();if(new TextEncoder().encode(raw).length>300000)throw Error("Límite de petición.");
      msg=JSON.parse(raw);
    }catch{return response(null,null,{code:-32700,message:"Parse error"});}
    if(!msg||msg.jsonrpc!=="2.0"||typeof msg.method!=="string")return response(msg?.id??null,null,{code:-32600,message:"Invalid Request"});
    if(!Object.prototype.hasOwnProperty.call(msg,"id"))return new Response(null,{status:204});
    const id=msg.id;
    if(msg.method==="server/discover")return response(id,{supportedVersions:["2026-07-28"],capabilities:{tools:{}},serverInfo:{name:"tacmag-mcp",version:"0.2.0"}});
    // Support initialize for existing Streamable HTTP clients as well.
    if(msg.method==="initialize")return response(id,{protocolVersion:["2025-03-26","2025-06-18","2025-11-25","2026-07-28"].includes(msg.params?.protocolVersion)?msg.params.protocolVersion:"2026-07-28",capabilities:{tools:{}},serverInfo:{name:"tacmag-mcp",version:"0.2.0"}});
    if(msg.method==="ping")return response(id,{});
    if(msg.method==="tools/list")return response(id,{tools:REMOTE_TOOLS});
    if(msg.method==="tools/call"){
      try{return response(id,invoke(msg.params?.name,msg.params?.arguments));}
      catch(e){return response(id,textResult(String(e.message||"Proyecto inválido."),true));}
    }
    return response(id,null,{code:-32601,message:"Method not found"});
  }};
}
