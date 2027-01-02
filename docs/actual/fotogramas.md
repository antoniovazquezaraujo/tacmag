# Fotogramas: imagen completa y doble búfer distribuido

El coordinador conserva la geometría y los IDs. Para animar una imagen
no envía una orden LIGHT/OFF a cada píxel. Asigna índices de 0 a 127 a los
IDs de pantalla (sin incluir pasarelas ni otros módulos) y transmite
un fotograma RGB indexado a todos. Cada píxel guarda **solo** su índice,
el siguiente color y el identificador de cuadro. No necesita almacenar
la pantalla ni conocer sus coordenadas. El presente color se conserva
hasta recibir la presentación del cuadro que ha preparado.

## Formato del protocolo v0, extensión firmware 0.2

Todos los enteros multibyte son little-endian. Se usa el mismo encabezado,
COBS, CRC, deduplicación, TTL y difusión del protocolo v0. Payload máximo
48 bytes, sin cambiar el conector ni la velocidad de línea.

| Tipo | Payload |
|---|---|
| 0x46 FRAME_MAP | generación u16, primer índice u8, IDs u32 consecutivos (hasta 11). Solo el ID incluido guarda su índice. |
| 0x47 FRAME_DATA | generación u16, cuadro u16, primer índice u8, cantidad u8, codificación u8, brillo u8, datos. |
| 0x48 FRAME_PRESENT | generación u16, cuadro u16. Presenta solo el color preparado del mismo cuadro. |

Codificación de DATA: 0 = RGB24 directo (hasta 13 entradas por trama);
1 = paleta de un RGB y sin índices; 2 = dos RGB y un bit por píxel;
4 = cuatro RGB y dos bits por píxel. Los índices ocupan los bits menos
significativos primero. Si no cabe, se fragmenta por intervalos de
índices. Los formatos admiten 128 píxeles y cualquier color RGB; la
paleta es una compresión automática, no una restricción de la API. Una
imagen monocroma de 40 píxeles ocupa 19 bytes de payload más 4 bytes
para presentar, en lugar de hasta 40 órdenes LIGHT/OFF individuales.

La asignación se repite al cambiar IDs y se refresca por fragmentos.
El maestro deja tiempo de propagación entre preparar y presentar; el
destino aplica solo el cuadro correspondiente. No se envían ACK por
píxel en cada fotograma: se conserva la imagen anterior si falta su
fragmento y la siguiente imagen completa recupera el estado. Se
descartan cuadros antiguos, generaciones que no correspondan y órdenes
de un coordinador ajeno. Las órdenes ordinarias cancelan el cuadro
pendiente. El límite de brillo físico/software continúa vigente.

El PRESENT es una difusión, **no** una sincronización de reloj
submilisegundo. En hardware existirá el retardo de propagación entre nodos;
si es necesario se añadirá CLOCK_SYNC y una fecha de presentación común.
En Studio una malla 8×5 ha mostrado 2 ciclos de letras en pasos de unos
200 ms, con mapas reanunciados ocasionalmente. Falta medir latencia,
tramas perdidas y estabilidad en los contactos reales, y la mezcla
de firmware anterior no está soportada para esta API. No sustituye a la
validación física de potencia.

La API Lua `tacmag.frame({[id]="#rrggbb", ...}, brillo)` es independiente
de la geometría y no obliga a usar texto, una paleta ni un juego concreto.
El resultado booleano permite contrapresión: si devuelve false, el
programa espera antes de avanzar el estado de su animación.
