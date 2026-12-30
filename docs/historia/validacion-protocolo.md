> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación de protocolo y malla (software, 2026-12-30)

Frente 1 de la validación software previa a comprar hardware:
robustez del protocolo v0 (COBS+CRC16, semidúplex open-drain a
19200 baudios, reenvío con deduplicación `(src,seq)`+TTL) y de la
malla maestro RP2354 / esclavos CH32V203.

Herramienta nueva: `firmware/robustez/` — simulador temporizado con
la lógica portable real de esclavo y maestro, tiempo de cable
realista (byte 8N1 = 10 bits = 0,5208 ms, no 1 ms por trama), CSMA
con backoff, colisiones wired-AND e inyección de fallos; más
fuzzing determinista del codec/parser. Todo reproducible:

```sh
cd firmware/robustez && make test && make test-asan
```

Checks nuevos: **463** de escenarios de malla y **10 040** de
fuzzing (que incluyen 20 000 roundtrips aleatorios, 12 720
mutaciones de 2 bits, 200 000 mutaciones aleatorias y 1 MB de
ruido). Con las baterías previas, el proyecto suma **11 277 checks**
en verde, también con ASan/UBSan, y el firmware modificado compila
para los chips reales (esclavo CH32V203: 12 584 B text, 4 320 B bss;
maestro Pico 2: 234 712 B text, 17 388 B bss).

## Bugs reales encontrados y corregidos

La batería nueva se escribió primero contra el código existente:
**31 fallos** que destaparon estos bugs, todos corregidos en el
código portable (cada corrección va comentada en su sitio):

1. **El ACK no era salto a salto.** Solo confirmaba quien era el
   destino o broadcast, así que un toque a varios saltos reintentaba
   en vano en el primer salto (el intermedio descartaba los
   reintentos por dedup) y los demás saltos no reintentaban nunca.
   Ahora cada vecino confirma la trama que le entregaron, el reenvío
   conserva `ACK_REQUESTED`, y un duplicado se re-ACKa sin
   reprocesarse. Reintentos: 3 → **7** (ventana ~1 s).
2. **El maestro no reintentaba órdenes** (pedía ACK pero no lo
   esperaba) y su dedup descartaba duplicados sin re-ACKar. Ahora
   tiene pendiente ACK con reintentos, cola de órdenes con ritmo
   por lado de salida (25 ms), fusión por destino y caché de última
   orden (un re-render idéntico no genera tráfico; caduca a los 2 s).
3. **Las órdenes inundaban la malla** (~45 transmisiones por orden
   en 5×5). Ahora el maestro adjunta la ruta BFS tras el payload
   (lados empaquetados a 2 bits, cada esclavo consume su salto) con
   inundación de reserva si el vecino de ruta no está; los esclavos
   además aprenden rutas `(dst → lado)` de las tramas que pasan.
   Una orden a 8 saltos son 8 transmisiones + 8 ACK.
4. **La forma caducaba en reposo.** Un nodo lejano silencioso salía
   del grafo a los 6 s porque su heartbeat TTL 1 nunca llega al
   maestro: tras 10 s de reposo el maestro solo conocía a sus
   vecinos directos y rechazaba órdenes al resto. Ahora solo
   expiran los nodos sin aristas; las aristas directas caducan por
   silencio del vecino físico (3,5 s) y las lejanas por informe de
   desconexión.
5. **Un píxel reiniciado quedaba mudo** (toque tras boot: 0/20).
   Reutilizaba secuencias que los vecinos aún deduplicaban. Ahora la
   secuencia se siembra al boot (id+reloj+contador) y las entradas
   de dedup caducan a los 10 s. Toque tras boot: 20/20.
6. **El coordinador remoto nunca expiraba** y el padre quedaba fijo
   aunque su camino muriera. Ahora el anuncio expira a los 3,5 s, el
   padre se reelige en cada época de anuncio (primera copia en
   llegar = camino más corto) y si el padre cae, el toque inunda
   hasta reparentar. Con dos maestros hay elección determinista
   (maestro gana a USB, entre iguales id menor, vigente mientras
   anuncie), relevo al irse el ganador y las órdenes del perdedor
   se ignoran.
7. **Informes de vecino**: solo informan los lados este/sur (cada
   arista la cuenta un extremo), acompasados a 50 ms, con ACK,
   repetición única a los 3 s (sana informes perdidos en bucles de
   padres transitorios del boot) y refresco cada 30 s desfasado.
   Sin coordinador ya no salen en broadcast.
8. **Eco propio y duplicados tardíos**: un nodo reenviaba su propia
   trama si le volvía en bucle, y una copia tardía de una orden
   vieja la reaplicaba. Ahora `src == id` se descarta y la dedup va
   antes de aplicar (con re-ACK).
9. **BREATHE con periodo 1 ms dividía por cero** (payload hostil o
   error de la app). Corregido; el fuzzing de parámetros del motor
   de luz lo cubre.
10. **El maestro virtual de host-sim anunciaba con TTL 1**: los
    esclavos a más de un salto nunca aprendían coordinador. Ahora
    anuncia como el real (TTL 16 reenviado), deduplica y siembra su
    secuencia.
11. **HAL CH32**: si el anillo TX no tenía sitio, encolaba media
    trama, que además se fusionaba con la siguiente y la hacía
    perder. Ahora el encolado es atómico por trama.
12. Menores: guarda de lado en `rx_byte` del esclavo, tramas con
    `src=0` o `ttl=0` descartadas, ACK solo casa si secuencia **y**
    origen confirmado coinciden, deadlines ACK seguros ante el wrap
    de reloj de 32 bits, boot frío limpia parsers/dedup/rutas/límite
    de brillo como en la placa.

## Codec y parser (fuzzing)

| Prueba | Resultado |
| --- | --- |
| Roundtrip aleatorio | 20 000/20 000, ningún `0x00` interno |
| Truncamientos de una trama | 0 aceptados |
| Volteo de 1 bit (160) | 0 aceptados |
| Volteo de 2 bits (12 720) | 0 aceptados distintos* |
| Mutaciones aleatorias (200 000) | 0 aceptadas distintas |
| Ruido puro 1 MB en el parser | 0 falsas tramas; resync a la primera |
| Ráfagas de ruido entre tramas | 1 000/1 000 recuperadas |
| Overflow sin delimitador (100 KB) | descarta y resincroniza |
| Dedup | repetición, expulsión por anillo y caducidad correctas |

\* Algunas mutaciones COBS decodifican a la misma trama
(codificación no canónica): no es falsa aceptación. Si se corrompe
el delimitador `0x00`, se pierde esa trama y puede perderse la
siguiente fusionada; la tercera entra. Es inherente a COBS.

## Tiempos y ancho de banda a 19200

Tamaños en el cable (COBS+delimitador) y tiempo de medio:

| Trama | Bytes | ms | Máx/s por enlace |
| --- | ---: | ---: | ---: |
| TOUCH | 21 | 10,9 | 91 |
| HELLO / LIGHT | 22 | 11,5 | 87 |
| HEARTBEAT | 23 | 12,0 | 83 |
| ACK / NEIGHBOR | 24 | 12,5 | 80 |
| BLINK/BREATHE | 26 | 13,5 | 74 |
| OFF | 18 | 9,4 | 107 |
| Payload máximo | 66 | 34,4 | 29 |

Una orden con ruta adjunta crece 2–5 bytes según saltos. Latencia
en línea sin carga: toque→maestro 18 ms a 1 salto, 44 ms a 4,
88 ms a 8, 154 ms a 14 (~11 ms/salto); orden→LED 26/64/118/210 ms
en los mismos casos.

Descubrimiento completo (forma con coordenadas + coordinador
aprendido por todos), boot simultáneo:

| Malla | Descubrimiento | Tramas | Reposo (enlace cuello) | Actualización completa |
| --- | ---: | ---: | ---: | ---: |
| 3×3 | 0,17 s | 124 | 4,5 % | 8 órdenes en 0,15 s |
| 5×5 | 0,84 s | 578 | 5,1 % | 24 órdenes en 0,60 s |
| 8×8 | 1,57 s | 2 810 | 7,6 % | 63 órdenes en 1,69 s |
| Letras 11×5 | 2,08 s | 2 629 | 7,1 % | 54 órdenes en 1,48 s |

La actualización completa en ráfaga la dosifica la cola del
maestro; el enlace cuello llega al ~91 % durante la ráfaga y no se
pierde ninguna orden con cola TX de 32 tramas/lado. Con cola de
11/lado (anillo HAL de 256 B) el descubrimiento 8×8 tarda 3,6 s con
58 descartes que los reintentos y la repetición de informes sanan;
en ráfaga de letras con cola de 8/lado llegan 48/54 y el refresco
de la app completa el resto. Recomendación: anillo TX ≥ 512 B/lado
o cola ≥ 16 tramas/lado en el HAL.

**Letras**: un paso de scroll que cambia 18/54 píxeles tarda
0,77 s → **~1,3 pasos/s** sostenibles en 11×5 con órdenes por
píxel. El cuello es el primer enlace del maestro (orden+ACK ≈
26 ms de medio por orden y lado). Para scroll más rápido hace falta
diff en la app (ya hay fusión/caché en el maestro), órdenes por
columna, o animación local temporizada (BLINK/BREATHE/PATTERN no
consumen ancho de banda por fotograma). 19200 basta para toques,
órdenes de cambio y animaciones locales; no para vídeo por píxel.

Boot escalonado 7 ms/píxel en 8×8: forma completa 3,9 s tras el
último. Toque de esquina durante una actualización completa 8×8:
629 ms (las órdenes en vuelo ocupan los enlaces; no hay prioridad
para toques).

## Fallos inyectados

Toque a 4 saltos, 50 intentos por configuración:

| Fallo por trama en el medio | Entregados |
| --- | ---: |
| Pérdida 5 % / 10 % / 20 % | 50 / 50 / 48 |
| Corrupción 1 bit 10 % / 20 % | 47 / 47 |
| Duplicado retardado 50 % | 50 (nunca cuenta doble) |
| Pérdida+corrupción 10 %+10 % | 49 |
| Orden con pérdida+corrupción 10 %+10 % | 29/30 aplicadas |

Colisiones: 8 toques simultáneos en 3×3 llegan 8/8 con CSMA
(0 colisiones en el modelo) y 6/8 sin CSMA, cuyo descubrimiento ni
siquiera completa (forma 1/9 a los 10 s). El CSMA con backoff no es
opcional.

Microcortes: corte global de 200 ms al tocar → entregado en 273 ms
por reintento; rebote 5 ms abierto/5 ms cerrado durante 500 ms →
entregado; corte de enlace de 1 s → el toque nacido en el corte se
pierde (ventana de reintentos ~0,96 s) pero el siguiente entra y la
forma no se resiente; corte de 4 s → vecino dado por perdido,
coordinador olvidado por el aislado y recuperación al volver.

Hot-plug y energía: quitar el puente de una línea parte la malla y
al reponerlo se recompone en 0,64 s; píxel nuevo al final
descubierto en 0,98 s; quitar el vecino directo del maestro se nota
en la forma a los 3,45 s; 3×3 sin centro sigue entregando el toque
de la esquina rodeando el hueco; mitad de un 5×5 sin energía queda
apagada del todo (forma 15/25, su toque no existe) y al volver la
energía la forma completa tarda 0,97 s.

Maestro: si desaparece, a los 5 s los esclavos han olvidado al
coordinador, conservan su luz y el toque en broadcast no cuelga
nada; maestro reiniciado redescubre en 0,81 s. Dos maestros:
convergencia al de id menor, toque solo al ganador, órdenes del
perdedor ignoradas y relevo 4,0 s después de irse el ganador.

Límites medidos: TTL 16 alcanza el salto 16 y no el 17 (una malla
de diámetro >16 necesita subir el TTL); id duplicado degrada a un
solo nodo lógico sin cuelgue; wrap de reloj de 32 bits cruzado sin
efecto en toque/orden.

## Qué queda probado y qué solo puede probarse en hardware

Probado en software (lógica portable real, tiempo de cable
realista): codec/parser ante ruido y corrupción, dedup/TTL,
ACK salto a salto y reintentos, descubrimiento y forma en
3×3/5×5/8×8/11×5, reposo sin caducidad, actualización completa y
scroll con sus tiempos, pérdidas/corrupción/duplicados, colisiones
con/sin CSMA en el modelo, microcortes y rebotes, hot-plug,
fragmento sin energía, desaparición/reinicio/relevo de maestro,
reinicios repetidos, inyección forjada/duplicada/reordenada y wrap
de reloj.

Solo hardware puede probarlo:

- Tasa de error real a 19200 con contactos magnéticos al unir,
  separar y flexionar; rebotes y microcortes reales (duración y
  forma), y si el pull-up y los niveles open-drain aguantan la
  capacitancia de la malla.
- Colisión eléctrica real: detección durante la transmisión (el HAL
  CH32 escucha antes de hablar pero aún no aborta al detectar la
  línea baja al soltarla) y eficacia del backoff con relojes reales
  con deriva.
- Interacción ISR/USART con WS2812B y TouchKey (jitter, falsos
  toques), y si el tick de 1 ms basta para dosificar colas.
- Caída de tensión y realimentación por el hilo de datos en
  fragmentos sin energía, consumo y límite de brillo real.
- Deriva de baudios entre nodos y tolerancia del muestreo.

## Limitaciones conocidas que quedan

- **Un solo pendiente ACK por nodo**: en ráfagas, solo la última
  orden propia (o el primer reenvío) tiene reintento garantizado;
  el resto se apoya en el ACK salto a salto aguas abajo y en el
  refresco de la app. Medido: basta para los escenarios anteriores,
  pero es el primer sitio a revisar si aparecen pérdidas en placa.
- **Reordenación press/release**: si un press retardado llega tras
  el release, el maestro se queda con `pressed=1`. No hay orden por
  secuencia en el maestro (la semilla de secuencia al boot lo hace
  ambiguo); mitigación futura: contador de evento en el payload
  TOUCH o marca temporal del coordinador.
- **Sin autenticación**: cualquiera con acceso físico a un contacto
  puede inyectar tramas; las órdenes de un maestro no coordinador
  ya se ignoran, pero un atacante puede suplantar al coordinador.
  Aceptado en prototipo; firmware/apps necesitarán firma.
- **Cola de órdenes del maestro de 64**: un panel mayor que 64
  píxeles en ráfaga completa necesita que la app trocee o reintente
  (devuelve `false` y cuenta el descarte).
- **Descubrimiento 8×8 ~1,6 s** (3,6 s con cola TX pequeña): es el
  precio de serializar informes+ACK por los enlaces raíz a 19200.
