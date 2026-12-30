# Emulador de malla TacMag en PC

Ejecuta la **lógica portable real del nodo esclavo**
(`firmware/ch32v203-node/tacmag_node.c` + motor de luz) como nodos
virtuales en una rejilla, conectados por enlaces serie virtuales que
transportan las **tramas reales del protocolo v0** (COBS + CRC, byte a
byte, con retardo de 1 ms por enlace). Incluye un maestro virtual
mínimo (HELLO de coordinador, recibe toques, envía órdenes de luz,
ACK de enlace) e inyección de fallos.

```sh
cd firmware/host-sim
make test   # tests automáticos
make demo   # escenario en consola
```

## Qué se puede hacer

- Montar mallas en rejilla (línea, 2×2, formas con huecos) de esclavos
  + maestro virtual, hasta 64 nodos.
- Tocar un píxel y ver si el toque llega al maestro; ordenar luz desde
  el maestro y leer el LED resultante de cada esclavo.
- **Fallos**: microcorte de enlaces durante N ms, corromper o perder
  los próximos N bytes, quitar/poner píxeles, quitar/poner energía a
  un nodo (fragmento sin energía = apagado, parte la malla).
- Contadores de bytes/corruptos/perdidos/cortados y estadísticas por
  nodo (reenvíos, toques, timeouts ACK).

## Qué demuestran los tests

- Toque del extremo de una línea maestro+3 esclavos llega al maestro
  por reenvío multi-salto; la orden de luz llega al extremo sin
  encender a los intermedios, con el límite de brillo aplicado.
- Fragmento sin energía: el nodo intermedio apagado parte la malla,
  el toque lejano no llega (timeout ACK) y al volver la energía hay
  boot y la malla se recompone.
- Microcorte de 200 ms justo al tocar: el reintento ACK lo recupera.
- Bytes corruptos: la trama se descarta por CRC; si se corrompe el
  terminador COBS, el parser se resincroniza en el siguiente `0x00` y
  puede perder una trama extra (comportamiento real, documentado en
  el test).
- Quitar/poner un píxel parte y recompone la malla; en 2×2 el toque
  llega pese al bucle (deduplicación).

## Qué NO emula

- TouchKey real ni su parte analógica (sensibilidad, falsos toques,
  calibración tras el difusor).
- Niveles eléctricos, SPICE, consumo/autonomía, caída de tensión,
  realimentación por datos, colisiones open-drain reales.
- El CH32V203 en sí: ni tiempos exactos de ISR/USART, ni pinmux, ni
  herramientas WCH. El retardo de enlace (1 ms) es aproximado: a
  19200 baudios una trama corta son ~10 ms en el cable real.
- El maestro real con Lua (RP2354A): el maestro virtual es un mínimo
  de protocolo, no el runtime de aplicaciones.

Es un emulador de **protocolo y lógica de nodo**: sirve para validar
reenvío, dedup/TTL, ACK/reintentos, apagado sin energía y recuperación
tras fallos antes de tener placas. No sustituye a la prueba eléctrica.
