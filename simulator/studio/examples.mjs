// Each example is actual source, never a JS mirror.
export const examples = [
 ["luz-derecha","Luz a la derecha","Toca un píxel: su vecino derecho cambia de estado. Si no tiene vecino, se explica en el registro.",3],
 ["forma-viva","Forma viva","El borde se vuelve azul y el interior respira en turquesa. Añade o retira piezas mientras se ejecuta; el programa actualiza su forma.",9],
 ["contador","Contador","Un toque suma 1 hasta diez; dos toques rápidos reinician. El brillo indica el valor y el registro muestra el número.",1],
 ["intellilamp","IntelliLamp","Toca el maestro para recorrer apagado, cálido, respiración, SOS y semáforo.",1],
 ["tres-en-raya","Tres en raya","Dos jugadores alternan al tocar celdas vacías. Después de terminar, un toque reinicia la partida.",9],
 ["simon","Simon","Observa la secuencia de colores y repítela tocando las casillas.",9],
 ["dibujo","Dibujo","Toca para cambiar de color; mantén pulsado para borrar. Explora la malla mientras pintas.",9],
 ["dado","Dado","Toca para lanzar un dado luminoso.",9],
 ["mezclador","Mezclador RGB","Desliza desde el centro hacia los bordes para ajustar los canales de color. El tablero cambia de color mediante un fotograma completo.",9],
 ["semaforo","Semáforo","Ciclo de colores con toque de peatón para acortar el verde.",9],
 ["ambiente","Ambiente","Cambia de paleta tocando; mantén el toque para pausar o continuar.",9],
 ["reloj","Reloj","Izquierda ajusta la hora, derecha los minutos. No tiene hora real.",35],
 ["temporizador","Temporizador de malla","Izquierda añade tiempo; derecha inicia o pausa la cuenta atrás.",42],
 ["metronomo","Metrónomo de malla","Izquierda reduce 5 BPM y derecha aumenta 5 BPM.",35],
 ["letras","Letras","HOLA se desplaza de derecha a izquierda una columna cada vez, usando letras de 3×5. El nuevo motor prepara y presenta cada fotograma de forma conjunta. Si cabe toda la palabra, queda fija.",40],
 ["invaders","Invaders","En cualquier rectángulo de al menos 3×4: las dos esquinas inferiores azules mueven la nave y las teclas naranjas justo encima disparan. Los controles se iluminan al inicio y se apagan al jugar. Derriba los invasores verdes antes de que lleguen a la nave cian: la nave destella al disparar y cada impacto se ilumina en blanco, naranja y rojo solo en la casilla alcanzada.",12],
 ["snake","Snake","Las cuatro teclas azules destellan al inicio: las dos de abajo a la izquierda son izquierda/derecha; las dos últimas de la columna derecha son arriba/abajo. Pulsa una dirección para empezar, come los puntos naranjas y evita chocar. Otro toque tras el fin reinicia.",35],
];
export function template(n){
  let w,h;
  if(n===1){w=1;h=1;}else if(n===3){w=3;h=1;}else if(n===9){w=3;h=3;}
  else if(n===35){w=7;h=5;}else if(n===42){w=7;h=6;}else if(n===40){w=8;h=5;}
  else if(n===12){w=3;h=4;}else return [];
  return rectangle(w,h);
}
// Custom rectangles use the same centered grid and master placement.
export function rectangle(w,h){
  if(!Number.isInteger(w)||!Number.isInteger(h)||w<1||h<1||w>8||h>8)
    throw Error("El ancho y el alto deben ser números enteros entre 1 y 8.");
  let cells=[],ox=Math.floor((8-w)/2),oy=Math.floor((8-h)/2);
  for(let y=0;y<h;y++)for(let x=0;x<w;x++)cells.push({x:x+ox,y:y+oy,master:x===0&&y===0});
  return cells;
}
