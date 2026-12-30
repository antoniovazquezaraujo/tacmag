> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Comunicación eléctrica entre píxeles

La comunicación de TacMag no debería depender de radio entre píxeles. La
opción más sencilla y robusta para el primer prototipo es usar **contactos
eléctricos dedicados en cada lado**: energía por unos contactos y datos por
otros. Cada píxel habla solo con sus vecinos físicos y los mensajes avanzan
de salto en salto por la malla.

## Contactos por lado

Orden adoptado el 2026-12-30 (sustituye a `+ D GND D +`, que duplicaba
`+` pero dejaba un solo GND llevando toda la corriente del borde):

```text
+  GND  D  GND  +
```

- `+`: alimentación, duplicado para repartir corriente y dar redundancia.
- `GND`: masa común, **también duplicada**: cada contacto de potencia
  lleva la mitad de la corriente del borde si el reparto es bueno.
- `D`: datos, un solo contacto central por borde. Se pierde la
  redundancia (y la opción de par diferencial) del segundo `D`; a
  cambio los dos GND flanquean a D como guarda/retorno cercano y el
  phantom power queda acotado a 4 líneas (ver más abajo).
- Dos imanes pequeños para unión mecánica, separados de los contactos
  eléctricos.

### Simetría al girar 180°

El orden es un palíndromo: al girar el píxel 180° (o al enfrentar dos
bordes en espejo), la posición *i* de un borde se enfrenta a la *6−i*
del otro:

| Posición | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Este borde | `+` | `GND` | `D` | `GND` | `+` |
| Borde enfrentado (girado) | `+` | `GND` | `D` | `GND` | `+` |

Es decir: `+` con `+`, `GND` con `GND` y `D` consigo mismo en el
centro. Gire como gire el píxel (múltiplos de 90°), nunca hay
polaridad invertida ni datos contra alimentación. Comprobado por
código en el selftest de `sim/potencia.py` (`contactos_enfrentados`).

Lo que la simetría **no** protege es el desplazamiento lateral de un
paso al acoplar torcido: corrido un paso, `+` cae sobre `GND` (corto
directo del bus, antes caía sobre D). La defensa es mecánica
(poka-yoke macho/hembra, contactos retranqueados, imanes que alinean
antes de que toquen los contactos) más el límite de corriente/eFuse
en cada fuente (≤1 A por módulo). Con el desplazamiento de un paso,
D cae sobre GND: bus a masa, eléctricamente inocuo.

### Efecto en la caída de tensión

Resistencia de lazo de un borde (Rc = resistencia por contacto,
pista 20 mΩ/lazo): antes `1,5·Rc + 0,02 Ω`, ahora `Rc + 0,02 Ω`.

| Rc/contacto | 50 mΩ | 100 mΩ | 250 mΩ |
|---|---:|---:|---:|
| `+ D GND D +` (antes) | 0,095 Ω | 0,17 Ω | 0,40 Ω |
| `+ GND D GND +` (ahora) | 0,07 Ω | 0,12 Ω | 0,27 Ω |
| Mejora | −26 % | **−29 %** | −32 % |

Consecuencias en el modelo (`sim/potencia.py`, tablas en
`sim/potencia-tablas.md`): 5×5 desde una esquina en blanco (Rc =
100 mΩ) pasa de 4,66 V a **4,76 V** en el píxel lejano y el contacto
más cargado baja de 0,90 A a **0,45 A** (dentro del límite de diseño
de 0,5 A/contacto); con cargador de 2 A ese 5×5 ya no necesita
límite de brillo por contacto (antes 44 %). La cadena 1×16 típica
desde un extremo pasa de 4,49 V a 4,64 V. El desplazamiento de masa
entre vecinos (bounce GND) se parte a la mitad: 25 mV a 0,5 A de
borde con Rc = 100 mΩ. La redundancia no duplica la capacidad
garantizada: si un contacto de un rail no toca, el otro lleva todo.

Secuencia de acople recomendada (si la mecánica lo permite con
láminas/pogos de distinta longitud): GND toca primero y se separa
último, después D, y `+` toca último y se separa primero. Así el
retorno existe antes que datos y alimentación, y la ventana de
acople parcial que causa phantom (abajo) se acorta.

## Enlace de datos recomendado para v0

Para el prototipo inicial: **serie semidúplex por cada borde**, parecido a
un UART de un solo hilo.

- Nivel lógico de 3,3 V con salida open-drain. Por línea D, de fuera
  adentro: contacto → resistencia serie de **1 kΩ** → aislamiento
  power-off → pin, con pull-up de **10 kΩ** a 3,3 V en el lado MCU
  del aislamiento (ver «Phantom power»). Nivel bajo en el receptor
  ≈0,55 V (margen 0,44 V sobre VIL ≈0,99 V); subida open-drain con
  los dos pull-ups en paralelo (5 kΩ) y 100 pF de línea: τ ≈0,5 µs.
- Reposo en alto; quien transmite baja la línea para enviar bits.
- Velocidad v0: 19200 bit/s (firmware actual), con margen de sobra
  para subir si los contactos se comportan bien.
- Tramas pequeñas con preámbulo, longitud, tipo, origen, destino, secuencia,
  TTL, payload y CRC.
- Confirmación `ack` y reintentos cuando un contacto falla un instante.
- Escucha antes de transmitir y espera aleatoria breve si ambos vecinos
  quieren hablar a la vez.
- Deduplicación por origen y secuencia para que un mensaje reenviado no
  circule eternamente.

Con un solo `D` por borde no hay par diferencial ni contacto de datos
de reserva: si ese contacto falla, ese enlace cae y el protocolo
reintenta/reparenta por otros lados (CRC + ACK salto a salto ya
previstos). Es el precio del segundo GND; el modelo dice que compensa
(−29 % de caída y mitad de corriente por contacto).

## Energía y datos separados

Separar energía y datos simplifica mucho:

- La alimentación puede ser una barra común, por ejemplo 5 V para LED y
  corriente entre piezas, con regulador local de 3,3 V para el
  microcontrolador.
- Cada borde debería tener limitación de corriente o eFuse para que un
  cortocircuito al montar no tumbe toda la malla.
- Protección ESD (TVS de baja capacidad a GND en cada D) y serie de
  1 kΩ, porque los contactos quedan expuestos y se tocan con los dedos.
  Si D se cortocircuita a +5 V, la inyección al raíl de 3,3 V vía diodo
  ESD queda en ~1,2 mA con 1 kΩ (5,5 mA con los 220 Ω antiguos).
- Condensadores locales y arranque suave para evitar caídas de tensión al
  conectar una pieza en caliente.
- Detección de vecino por actividad en datos, latidos periódicos y, si hace
  falta, una pequeña tensión de sensado en el contacto.

## Phantom power: fragmento sin energía que se enciende «a medias»

### Escenario exacto

La regla de producto es «sin USB ni batería encendida, apagado»
(`docs/actual/modulos.md`). El phantom **no** ocurre con el borde totalmente
acoplado: si `+` y `GND` tocan, el píxel recibe energía legítima por
el bus y pasa a formar parte del conjunto alimentado. Ocurre en
**acople parcial**: D (y normalmente GND) tocan pero `+` no — pieza
inclinada al acercarla, flexión que abre un extremo del borde, `+`
sucio/oxidado o con muelle vencido, o el instante de separación en
que `+` se suelta antes que D. También si un fragmento sin fuente se
apoya contra un píxel alimentado solo por los contactos de datos.

Mecanismo: vecino encendido → su pull-up a 3,3 V → serie → contacto D
→ serie → pin del píxel sin energía → diodo ESD del pin a su raíl de
3,3 V apagado (y en paralelo, su propio pull-up si cuelga del pin).
Ese raíl solo tiene como carga las fugas y el MCU intentando
arrancar, así que flota alto. Con un D por borde hay como máximo
**4 líneas** inyectando (antes, con dos D por borde, 8). Números del
modelo (`sim/potencia.py`, carga de raíl ligera = 10 kΩ):

| Líneas D | Pull-up/serie antiguos 4,7 kΩ/220 Ω | Adoptados 10 kΩ/1 kΩ sin aislamiento |
|---:|---:|---:|
| 1 | 1,85 V | 1,27 V |
| 2 | 2,23 V | 1,75 V |
| 4 | 2,48 V | 2,15 V |

(Con 8 líneas y valores antiguos se llegaba a 2,63 V.) La inyección
por pin es pequeña y no daña (≤0,55 mA con valores antiguos,
≤0,23 mA con los adoptados), pero 1,8–2,6 V es zona brownout: el MCU
puede arrancar a medias, ejecutar fuera de especificación, tocar
flash en zona insegura o encender el LED vía realimentación inversa
del LDO hacia el raíl de 5 V (que queda a ~1,7–2,1 V). Subir serie y
pull-up reduce la inyección pero **no** garantiza el apagado, y un
bleed capaz de mantener el raíl <0,5 V sin aislamiento (~140 Ω)
gastaría ~24 mA por píxel en funcionamiento normal: inviable.

### Solución adoptada (por píxel)

Defensa en tres capas; la primera elimina la inyección, la segunda
garantiza el estado, la tercera es firmware:

1. **Aislamiento power-off en cada D**: interruptor bilateral
   cuádruple con fuga `Ioff` especificada en apagado (familia
   74LVC4066 como candidata; verificar Ioff y Ron a 3,3 V en el
   datasheet de la pieza elegida antes de PCB). Un canal por borde.
   `OE` = power-good, con pull-down de 100 kΩ: sin energía el
   aislamiento está abierto por defecto y el contacto D solo ve la
   serie de 1 kΩ y la fuga del interruptor. El pull-up de 10 kΩ va
   **en el lado MCU** del aislamiento; si fuera lado contacto,
   inyectaría saltándoselo.
2. **Supervisor de tensión** sobre el raíl de 3,3 V, umbral
   **2,93 V** (familia TLV803E push-pull como candidata; confirmar
   sufijo/polaridad), que mantiene NRST y el `OE` del aislamiento
   hasta que el raíl es válido. Más **bleed de 22 kΩ** en el raíl de
   3,3 V (150 µA en funcionamiento) para hundir cualquier fuga
   residual, y pull-down de 10 kΩ en DIN del WS2812B para que el LED
   vea «apagado» durante cualquier transitorio.
3. **Guarda de raíl en firmware** (esclavo CH32V203, ya implementada):
   el HAL mide el bus de 5 V en PA4 (divisor 47 kΩ/47 kΩ, muestreo
   cada 5 ms) y el nodo solo arranca con bus **≥4,00 V estable
   20 ms**; si cae bajo **3,70 V durante 5 ms** se apaga de forma
   segura (LED off, sin TX, ignora RX/toques) y rearranca solo al
   recuperarse. Histéresis de 300 mV. Cubre también la caída de bus
   en funcionamiento, no solo el phantom.

Valores por línea D: serie 1 kΩ (0402, lado contacto), pull-up
10 kΩ (0402, lado MCU). Por píxel: 4× serie + 4× pull-up + bleed
22 kΩ + pull-down DIN 10 kΩ + pull-down OE 100 kΩ + divisor ADC
47 kΩ/47 kΩ (todos 0402) + 1 interruptor cuádruple + 1 supervisor.

### Raíl resultante con la solución (modelo)

La única inyección residual es la fuga `Ioff` del aislamiento
(supuesta 1 µA/línea típica, 10 µA/línea peor caso, a verificar)
sobre la carga del raíl en paralelo con el bleed de 22 kΩ:

| Líneas D | Carga 10 kΩ, Ioff típ. | Carga 10 kΩ, Ioff peor caso | Solo bleed, peor caso |
|---:|---:|---:|---:|
| 1 | 0,007 V | 0,069 V | 0,22 V |
| 2 | 0,014 V | 0,138 V | 0,44 V |
| 4 | **0,028 V** | **0,28 V** | 0,88 V |

Incluso el peor caso absoluto (4 líneas, Ioff máxima, ninguna carga
más que el bleed) deja el raíl en 0,88 V: muy por debajo del umbral
del supervisor (2,93 V) y del mínimo de funcionamiento del MCU, con
el aislamiento abierto por su pull-down. «Sin energía = apagado»
queda garantizado por construcción, no por suerte analógica.

### Coste y área por píxel (estimación, a confirmar al comprar)

| Pieza | Cant. | Encapsulado | Área aprox. | Coste aprox. |
|---|---:|---|---:|---:|
| Interruptor bilateral cuádruple con Ioff (74LVC4066 o equiv.) | 1 | TSSOP-14 / VQFN 3,5×3,5 | 12–22 mm² | 0,10–0,25 € |
| Supervisor 2,93 V (TLV803E o equiv.) | 1 | SOT-23-3 | ~9 mm² con pads | 0,08–0,20 € |
| Resistencias 0402 (4×1 kΩ, 4×10 kΩ, 22 kΩ, 10 kΩ, 100 kΩ, 2×47 kΩ) | 13 | 0402 | ~13 mm² con pads | 0,02–0,05 € |
| **Total** | | | **~35–45 mm²** (9–11 % de 20×20 mm) | **~0,20–0,50 €/píxel** |

Consumo añadido en funcionamiento: bleed 150 µA + divisor ADC 53 µA
+ supervisor/aislamiento ~7 µA ≈ **0,21 mA/píxel** (modelo de consumo
del firmware, `TACMAG_POWER_PHANTOM_GUARD_UA`), despreciable frente a
los ~25 mA típicos. Alternativa más barata sin aislamiento (solo
supervisor + BOR) deja el raíl flotando a ~2,2 V con el MCU en reset:
probablemente seguro, pero el apagado depende del BOR real del chip;
el aislamiento lo hace independiente del MCU y por eso se adopta.

Queda para hardware: medir Ioff real y Ron del interruptor elegido,
el umbral/delay reales del supervisor, y el phantom con osciloscopio
en acople parcial (1/2/4 líneas) antes de darlo por cerrado.

## Cómo viaja un mensaje por la red

Un píxel no transmite “a la red” de una vez. Transmite a un vecino por un
borde concreto. Ese vecino decide si el mensaje es para él, si debe
reenviarlo a otros vecinos o si ya lo había visto.

Ejemplo: una onda táctil.

1. El píxel tocado envía `onda` a sus vecinos.
2. Cada vecino se enciende, marca el identificador como visto y reenvía a
   sus otros vecinos.
3. El TTL y la deduplicación evitan bucles infinitos.

Ejemplo: estado de tres en raya.

1. El píxel tocado actualiza el tablero y sube la versión.
2. Envía el estado a sus vecinos.
3. Cada vecino acepta solo si la versión es más nueva y reenvía la novedad.

## Alternativas consideradas

### Datos sobre la alimentación

Modular la línea de energía ahorra contactos, pero mezcla datos con ruido de
PWM del LED, cambios de corriente y caídas de tensión. Es posible, pero más
difícil de depurar en un primer prototipo.

### Acoplamiento capacitivo o inductivo

Permitiría piezas selladas sin contactos expuestos y buena flexión, pero
exige alineación, electrónica analógica y más consumo. Interesante para una
versión posterior, no para validar la idea.

### Radio entre píxeles

Bluetooth o similar eliminaría contactos de datos, pero encarece cada
esclavo, consume más, complica saber quién es vecino físico de quién y hace
la topología menos tangible. La radio encaja en el maestro para hablar con
el móvil, no entre cada píxel.

## Flexión y contactos

Para que la malla pueda doblarse sin perder contacto:

- bordes redondeados o biselados que actúen como bisagra magnética;
- contactos tipo pogo pin o láminas elásticas cerca del eje de giro;
- pistas conductoras en arco para mantener contacto durante la flexión;
- duplicación de `+` y `GND` para que un contacto momentáneamente
  abierto no apague la pieza (D es único: su microcorte lo absorbe el
  protocolo);
- longitudes de contacto escalonadas: GND primero, D después, `+`
  último (y al separar, al revés);
- protocolo tolerante a microcortes: CRC, reintentos y latidos.

## Qué debe validar el prototipo

- Corriente máxima por contacto sin calentar ni caer tensión.
- Fiabilidad de datos al unir, separar, girar y flexionar.
- Phantom power en acople parcial (D/GND sin `+`): raíl sin energía
  con 1/2/4 líneas D, con osciloscopio; debe quedar <0,3 V.
- Falsos toques o resets al conectar en caliente.
- Ruido del LED sobre la línea de datos.
- Tiempo de descubrimiento de vecino y de propagación por varios saltos.
- Comportamiento si un contacto se ensucia, se oxida o queda medio apoyado.
