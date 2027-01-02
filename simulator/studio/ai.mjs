import {makeProject} from "./project.mjs";

// A small versioned reference built from firmware/rp2354-master/lua-api.md.
// It is sufficient for a model without tool access and does not invent API.
export const API_CONTEXT=`TacMag API Lua v1 (Lua 5.4, sandbox):
- Eventos: tacmag.on_touch(fn), on_release(fn), on_long_touch(fn), on_shape(fn), every(ms,fn), after(ms,fn).
  El toque pasa pixel={id,x,y,type}; on_release y on_long_touch añaden duración en ms. Long touch = 600ms (no es el gesto de encendido del laboratorio autónomo). Máx. 16 temporizadores, every >=10ms; after(0) siguiente tick. No hay cancelación: usa un token/estado.
- Geometría: tacmag.shape() => {width,height,count,is_rectangle}; tacmag.pixels() lista de píxeles; tacmag.pixel_at(x,y) => pixel o nil; tacmag.region_index(pixel,x,y,w,h) => índice base 0 o nil. Coordenadas relativas a la esquina superior izquierda de la forma descubierta, no a las posiciones físicas 0..7.
- Luz: tacmag.light(pixel,"#rrggbb",brillo opcional 0..1), tacmag.blink(pixel,color,periodo_ms,fase_ms), tacmag.breathe(pixel,color,periodo_ms), tacmag.pattern(pixel,"off"|"warm"|"breathe"|"sos"|"traffic"), tacmag.off(pixel), tacmag.all(color,brillo opcional), tacmag.clear(), tacmag.text(texto,offset,color,brillo opcional).
- Fotogramas (firmware 0.2+): tacmag.frame(coloresPorId[,brillo]), tabla [p.id] = "#rrggbb" (IDs omitidos apagados). Devuelve true solo si el fotograma fue aceptado; si false, reintenta el mismo fotograma en el siguiente tick, sin avanzar animación. No mezcles órdenes de luz individuales con frame en una misma animación.
- Utilidad: tacmag.now_ms() monótono módulo 2^32, tacmag.log(mensaje). Estado global en Lua local, un maestro; esclavos no ejecutan Lua. Solo librerías base, math, string y table, sin os/io/debug/package/coroutine/load. 64 KiB fuente, 192 KiB Lua, 20.000 instrucciones por evento. No bloquees un evento; usa temporizadores.
- Studio virtualiza alimentación binaria y no tiene hora civil real, Internet, sonido, radio ni batería en este perfil. No afirmes que controlas un dispositivo físico ni que has probado el código si no lo ejecutaste.`;
export function makePrompt({idea,cells,app,includeSource=false}){
  if(!idea.trim())throw Error("Describe primero qué quieres que haga TacMag.");
  if(idea.length>4000)throw Error("La petición es demasiado larga (máximo 4.000 caracteres).");
  const project=makeProject(cells,app);
  const skeleton={format:project.format,version:project.version,cells:project.cells,
    app:{id:project.app.id,name:project.app.name,version:project.app.version,
    source:includeSource?project.app.source:"-- Sustituir este comentario por tu aplicación Lua"}};
  return `Ayúdame a crear una aplicación TacMag real. No generes HTML, JS ni pseudocódigo.
Mi petición: ${idea.trim()}
${API_CONTEXT}

Trabaja con la malla actual de posiciones físicas (puedes proponer otra solo si es imprescindible, con un maestro y hasta 64 posiciones; x,y de 0 a 7). La app verá las coordenadas relativas de la forma.
Si tienes herramientas TacMag MCP, consulta tacmag_api y usa tacmag_project para crear un enlace que pueda abrir en Studio; si dispones de tacmag_simulate, verifica el escenario concreto antes de empaquetar. Si no tienes herramientas, devuelve un único bloque JSON válido, sin explicaciones dentro del JSON, en exactamente este formato:
${JSON.stringify(skeleton,null,2)}

${includeSource?"He incluido el código actual para que lo mejores; aumenta la versión si lo cambias.":"He incluido solo un marcador de código para que escribas desde cero. Elige un ID y nombre descriptivos."}
Conserva una sola app y su código fuente completo. Deja que el usuario revise, ejecute y pruebe antes de instalar.`;
}
