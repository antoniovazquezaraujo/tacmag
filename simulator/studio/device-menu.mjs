// The system menu represents the installed application, independent of Lua.
// Same 3×5 letter patterns as simulator/lua/letras.lua.
export const FONT = Object.freeze({
  "A": "010101111101101",
  "B": "110101110101110",
  "C": "011100100100011",
  "D": "110101101101110",
  "E": "111100110100111",
  "F": "111100110100100",
  "G": "011100101101011",
  "H": "101101111101101",
  "I": "111010010010111",
  "J": "001001001101010",
  "K": "101110100110101",
  "L": "100100100100111",
  "M": "101111111101101",
  "N": "101111111111101",
  "O": "010101101101010",
  "P": "110101110100100",
  "Q": "010101101110011",
  "R": "110101110101101",
  "S": "011100010001110",
  "T": "111010010010010",
  "U": "101101101101111",
  "V": "101101101101010",
  "W": "101101111111101",
  "X": "101101010101101",
  "Y": "101101010010010",
  "Z": "111001010100111",
  "0": "111101101101111",
  "1": "010110010010111",
  "2": "110001010100111",
  "3": "110001010001110",
  "4": "101101111001001",
  "5": "111100110001110",
  "6": "011100110101010",
  "7": "111001010010010",
  "8": "010101010101010",
  "9": "010101011001110",
  " ": "000000000000000",
  "!": "010010010000010",
  "?": "110001010000010",
  ".": "000000000000010",
  "-": "000000111000000"
});
// Both navigation bars use a quiet, neutral, vertical gradient.
export function menuBarColor(y,minY,maxY){
  const t=maxY===minY?0.5:(y-minY)/(maxY-minY);
  const channel=Math.round(144-128*Math.max(0,Math.min(1,t))).toString(16).padStart(2,"0");
  return "#"+channel.repeat(3);
}
export const MENU_DARK="#070a0d";
export const COLUMN_MS=180;
// Small 3×3 pictograms: lamp, counter, mesh, mixing, snake, invader...
export const ICONS=Object.freeze({
  intellilamp:"010111010",
  contador:"110010111",
  "forma-viva":"111101111",
  mezclador:"110011001",
  snake:"110010011",
  invaders:"101111010",
  dado:"101010101",
  reloj:"111110111",
  temporizador:"111010101",
  metronomo:"001010111",
  "luz-derecha":"010011010",
  dibujo:"001011110",
  "tres-en-raya":"111010111",
  semaforo:"010010010",
  simon:"110011101",
  ambiente:"101010001",
  letras:"111010010"
});
const key=p=>p.x+","+p.y;
function textOf(item){
  return (item.name||item.id||"?").normalize("NFD").replace(/\p{Mark}/gu,"").toUpperCase().replace(/\s+/g," ").trim()||"?";
}
export function glyphColumns(text){
  const columns=[];
  for(const char of text){
    const glyph=FONT[char]||FONT["?"];
    for(let x=0;x<3;x++)columns.push(Array.from({length:5},(_,y)=>glyph[y*3+x]));
    columns.push(["0","0","0","0","0"]);
  }
  columns.pop();return columns;
}
export function makeMenuFrame(cells,geometry,item,elapsedMs=0){
  const frame=new Map(cells.map(p=>[key(p),MENU_DARK]));
  const color=item?.color||"#181c24";
  if(!geometry.wide){
    if(geometry.master)frame.set(key(geometry.master),color);
    return {kind:"color",frame};
  }
  const inner=cells.filter(p=>geometry.region(p)==="center");
  for(const p of cells)if(geometry.region(p)!=="center")frame.set(key(p),menuBarColor(p.y,geometry.minY,geometry.maxY));
  if(!item||!inner.length)return {kind:"color",frame};
  const width=geometry.maxX-geometry.minX-1,height=geometry.maxY-geometry.minY+1;
  const x0=geometry.minX+1,y0=geometry.minY;
  const isComplete=inner.length===width*height;
  if(width>=5&&height>=5&&isComplete){
    const columns=glyphColumns(textOf(item)),oy=Math.floor((height-5)/2);
    const gap=3,offset=Math.floor(Math.max(0,elapsedMs)/COLUMN_MS)%(columns.length+gap);
    for(const p of inner){
      const x=p.x-x0,y=p.y-y0-oy;
      const col=columns.length<=width?x-Math.floor((width-columns.length)/2):(x+offset)%(columns.length+gap);
      if(y>=0&&y<5&&columns[col]?.[y]==="1")frame.set(key(p),color);
    }
    return {kind:"text",frame};
  }
  const fallback=(FONT[textOf(item)[0]]||FONT["?"]).slice(0,9);
  const icon=ICONS[item.id]||fallback;
  const iw=Math.min(3,width),ih=Math.min(3,height);
  const left=x0+Math.floor((width-iw)/2),top=y0+Math.floor((height-ih)/2);
  let lit=0;
  for(const p of inner){
    const x=p.x-left,y=p.y-top;
    if(x<0||x>=iw||y<0||y>=ih)continue;
    const sx=iw===1?1:Math.round(x*2/(iw-1)),sy=ih===1?1:Math.round(y*2/(ih-1));
    if(icon[sy*3+sx]==="1"){frame.set(key(p),color);lit++;}
  }
  // With very narrow or irregular meshes, never leave the selection blank.
  if(!lit)frame.set(key(inner[Math.floor(inner.length/2)]),color);
  return {kind:"icon",frame};
}
