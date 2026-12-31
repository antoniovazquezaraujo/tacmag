# Robustez de protocolo/malla TacMag

Validación software del protocolo v0 y de la malla antes de comprar
hardware. Resultados y límites en `docs/historia/validacion-protocolo.md`.

```sh
cd firmware/robustez
make test       # fuzzing codec/parser/dedup + escenarios de malla
make test-asan  # lo mismo con ASan/UBSan
```

## Piezas

- `tacmag_rsim.h/.c` — simulador temporizado: lógica portable real del
  esclavo (`tacmag_node`) y del maestro (`tacmag_master`) sobre
  enlaces semidúplex open-drain a 19200 baudios 8N1 (byte = 0,5208 ms),
  con cola TX por lado, CSMA con backoff 0–1,5 ms (desactivable para
  medir colisiones wired-AND), e inyección de fallos por trama:
  pérdida, corrupción de un bit, duplicado retardado, microcortes
  globales o por enlace (también a mitad de trama) y ruido crudo.
- `tests/test_fuzz.c` — fuzzing determinista del codec COBS+CRC, del
  parser de flujo, de la deduplicación y del motor de luz con
  parámetros hostiles.
- `tests/test_robustez.c` — escenarios: latencia por saltos, escalado
  3×3/5×5/8×8/panel de letras 11×5, descubrimiento, reposo,
  actualización completa y paso de scroll, pérdidas/corrupción/
  duplicados, colisiones con y sin CSMA, microcortes y rebotes,
  hot-plug, fragmento sin energía, maestro que desaparece y vuelve,
  dos maestros, reinicios repetidos, inyección de duplicados/
  reordenación/tramas forjadas, límite TTL, cola TX pequeña, boot
  escalonado, toque bajo carga, wrap de reloj e id duplicado.
  La prueba `test_master_relay` fuerza una cadena maestro–maestro–esclavo
  sin caminos alternativos. Verifica descubrimiento, luz, toques en ambos
  píxeles, un giro adicional, desconexión y relevo.
  Imprime líneas `MEDIDA` con los números del informe.

## Qué no modela

Niveles eléctricos ni forma de onda, tiempos de ISR del chip,
TouchKey analógico, consumo, caída de tensión, deriva de relojes
entre nodos ni error de baudios. Eso queda para la placa; el informe
separa qué está probado en software de qué solo puede probarse en
hardware.
