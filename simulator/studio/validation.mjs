export const SIDE = 8;
export function validateLayout(cells) {
  if (!Array.isArray(cells) || cells.length < 1 || cells.length > SIDE*SIDE ||
      cells.filter(c => c?.master === true).length !== 1) throw Error("Coloca exactamente un maestro.");
  const coords = new Set();
  for (const c of cells) {
    if (!c || !Number.isInteger(c.x) || !Number.isInteger(c.y) || c.x<0 || c.x>=SIDE ||
        c.y<0 || c.y>=SIDE || typeof c.master!=="boolean") throw Error("Celda inválida.");
    const key=`${c.x},${c.y}`;
    if(coords.has(key)) throw Error("Dos piezas ocupan la misma celda.");
    coords.add(key);
  }
  return [...cells].sort((a,b)=>Number(b.master)-Number(a.master));
}
export function validateApplication({id,name,version,source}) {
  if(typeof source!=="string") throw Error("El código Lua debe ser texto.");
  const size=new TextEncoder().encode(source).length;
  if(typeof source!=="string" || source.includes("\0") || size<1 || size>65536)
    throw Error("El código Lua debe ocupar entre 1 y 65.536 bytes de texto.");
  if(typeof id!=="string" || !/^[a-z0-9-]{1,31}$/.test(id)) throw Error("ID: 1–31 caracteres, minúsculas, cifras o guiones.");
  if(typeof name!=="string" || /[\r\n\0]/.test(name) || new TextEncoder().encode(name).length>47)
    throw Error("Nombre: máximo 47 bytes, sin saltos de línea.");
  if(typeof version!=="string" || !/^\d{1,4}\.\d{1,4}\.\d{1,4}$/.test(version)) throw Error("Versión: tres números de 0 a 9999 (p. ej. 1.0.0).");
  return {id,name,version:version.split(".").map(Number),source,size};
}
