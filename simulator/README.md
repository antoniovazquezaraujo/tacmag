# Simulador de TacMag

Primera versión funcional del simulador. Es una aplicación web autocontenida
(HTML/CSS/JS, sin dependencias externas) que modela cada píxel como un nodo
independiente.

## Cómo abrirlo

Abre `index.html` directamente en el navegador (doble clic). No necesita
servidor ni conexión a internet.

Opcionalmente, desde esta carpeta:

```bash
python3 -m http.server 8000
# y visitar http://localhost:8000
```

## Studio: editor Lua real

[Studio](studio/index.html) ejecuta el mismo binding Lua y firmware portable
mediante WebAssembly, permite crear mallas desde el móvil y descargar
paquetes v1 probados. Abrir mediante HTTP/HTTPS, no como fichero local.
Consulta [Studio](studio/README.md) y el [MCP local](../mcp/README.md).

## Laboratorio autónomo

Abre [un-pixel/index.html](un-pixel/index.html) para probar la interacción con
un único píxel. El modelo es independiente de la malla, no modifica sus
apps ni representa gestión eléctrica real. Más información en la
[propuesta de interfaz](../docs/actual/interfaz-un-pixel.md).

## Qué se puede hacer

- **Aplicaciones de ejemplo:** Intermitente, Onda táctil, Letras
  desplazándose (con texto editable), Tres en raya y Un píxel.
- **Tocar píxeles:** en el intermitente, tocar cualquiera lo enciende o
  apaga; en la onda, el toque se propaga de vecino en vecino; en tres en
  raya, cada toque coloca X u O por turnos sobre un tablero 3×3. La línea
  ganadora parpadea y tocar después del final reinicia la partida. En Un
  píxel, un maestro solo funciona como interruptor/señalizador: cada toque
  recorre apagado, luz fija, respiración, SOS en morse y semáforo.
- **Añadir píxeles en caliente:** esclavos, maestros (marcados
  con **M**) y módulos USB-C (marcados con **⏚**), pulsando o
  arrastrando sobre la rejilla.
- **Retirar píxeles durante la ejecución:** prueba clave del proyecto. Con el
  intermitente de tres píxeles en marcha, retira el central: el maestro
  sigue parpadeando y el esclavo separado se apaga al quedarse sin energía.
- **Escenas preparadas:** tres píxeles, rejilla 5×5, panel de letras, tres en raya 3×3 y un solo píxel.
- Pausar, cambiar la velocidad y ver estadísticas, registro de eventos y lo
  que sabe el píxel seleccionado (coordenada aprendida, vecinos, nodos
  conocidos por gossip, forma aprendida).

## Cómo está modelado (sin trampas globales)

- `model.js` contiene el modelo distribuido, separado de la interfaz.
- La clase `Mesh` representa solo el mundo físico: coloca piezas, crea
  enlaces entre aristas vecinas y transporta mensajes con un pequeño retardo.
- Cada `PixelNode` es independiente: no consulta la rejilla global ni el
  estado de otros nodos. Solo conoce sus cuatro puertos, los mensajes que
  recibe, su reloj y lo que aprende de sus vecinos.
- Al conectarse, los vecinos se saludan (`hola`) e intercambian identidad,
  tipo y coordenadas. Las coordenadas relativas se derivan de vecino en
  vecino; si se unen dos mallas con orígenes distintos, gana el origen de
  mayor rango (maestro > esclavo) y las coordenadas se reasignan por
  propagación.
- La aplicación entra por los maestros alimentados (como si llegara por Wi-Fi
  o cable) y se propaga de vecino en vecino mediante gossip. Las variables
  compartidas (por ejemplo, si el intermitente está activo) llevan versión y
  se replican igual.
- Cada nodo emite un latido periódico; con los latidos que le llegan por
  gossip aprende cuántos nodos hay y qué forma tiene la malla. Si un píxel se
  retira, su latido deja de llegar y los demás lo olvidan.
- La onda táctil es puramente local: cada nodo se enciende y reenvía el
  mensaje a sus vecinos con retardo, sin conocer la forma completa.
- En «Letras», cada nodo calcula localmente si debe encenderse a partir de su
  coordenada, la forma aprendida, el texto compartido y su reloj.

## API del modelo

La API JavaScript actual de `Mesh` y `PixelNode`, junto con el estado de la
API pública de aplicaciones todavía pendiente, está documentada en
[docs/historia/api.md](../docs/historia/api.md).

## Pruebas

Pruebas automatizadas del modelo con el ejecutor de pruebas de Node:

```bash
cd simulator
node --test tests/model.test.js
```

Cubren: descubrimiento de vecinos y coordenadas por mensajes, intermitente
de tres a dos píxeles (retirando el central y retirando un extremo),
propagación del toque, onda con retardo, letras que se desplazan y llegada
de la aplicación al nodo más lejano, añadir un píxel en caliente, apagado
de una componente sin fuente externa, una partida completa de tres en raya y
  los modos de un solo píxel.

## Limitaciones conocidas

- La rejilla es plana y ortogonal: aún no se simulan flexión, pliegues ni
  estructuras tridimensionales.
- La alimentación se simula de forma binaria: una componente funciona solo
  si contiene al menos una batería o una pasarela USB-C. Sin fuente de energía, los
  esclavos no se encienden, no responden a toques y no envían mensajes.
  Todavía no se simulan caídas de tensión, corriente por contacto, límites
  de potencia ni descarga de batería.
- Los relojes de los nodos avanzan al mismo ritmo; no se simulan derivas ni
  sincronización fina de fase.
- El gossip es una hipótesis de trabajo sencilla, no el protocolo definitivo:
  sirve para comprobar el comportamiento, no para medir eficiencia final.
