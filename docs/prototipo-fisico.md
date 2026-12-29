# Prototipo físico TacMag: dos piezas con ESP32-C3

Objetivo: dejar todo preparado para que, cuando lleguen las placas, la
primera prueba sea cablear y grabar, no diseñar. Prototipo feo y grande:
dos placas ESP32-C3 SuperMini (o equivalentes), un LED WS2812B y un sensor
táctil por pieza, unidos por cables que simulan un lado de contactos
`+ D GND D +`. Sin imanes ni carcasa hasta que el enlace funcione.

Decisiones ya tomadas que esto respeta: mismo chip para maestro y
esclavos (ESP32-C3), maestro coordina y mantiene el estado global,
esclavos con firmware fijo, sin maestro/USB el fragmento queda apagado,
funciona desde un píxel, tres en raya sí y ajedrez aparcado.

## Hallazgo importante: el ESP32-C3 no tiene tacto capacitivo propio

A diferencia del ESP32 clásico, S2 y S3, el ESP32-C3 **no lleva periférico
de sensor táctil capacitivo**; `touchRead()` no existe para él. Opciones:

1. **Módulo táctil externo tipo TTP223 por píxel** (elegido para el
   prototipo): barato, salida digital, funciona a través de plástico fino.
   Se alimenta a **3,3 V** para que su salida sea lógica de 3,3 V.
2. Medida capacitiva por software con ADC y resistencia grande: posible,
   pero frágil y sensible a ruido del LED y de la alimentación.
3. Cambiar de chip (S3 tiene tacto, pero es más grande/caro y rompe la
   decisión de mismo chip barato).

Consecuencia para el producto: cada píxel llevaría un chip táctil extra
(TTP223 o similar, céntimos en volumen, pero ocupa sitio en 2×2 cm) o hay
que reabrir la elección de microcontrolador. A decidir con datos del
prototipo: si el TTP223 responde bien a través del difusor, el coste es
asumible.

## Mapa de pines (ESP32-C3 SuperMini)

La SuperMini expone 13 GPIO (0–10, 20, 21) más `5V`, `GND` y `3V3`. El USB
nativo va por GPIO18/19 y no sale al borde. Pines a evitar:

- **GPIO2, GPIO8, GPIO9**: strapping, se leen al reset. GPIO9 bajo al
  arrancar entra en modo descarga; GPIO8 además suele llevar el LED azul
  de la placa; GPIO2 debe estar alto al reset. Nada de contactos de vecino
  ni sensores que puedan tirar de ellos durante el arranque.
- **GPIO18/19**: USB nativo (grabación y consola). No tocar.
- **GPIO20/21**: UART0 (consola y grabación por serie). Reservados para
  depurar; el chip escupe mensajes de arranque por GPIO21.
- **GPIO11–17**: flash interna en los módulos con flash en el encapsulado.
  No usar.
- **GPIO4–7**: JTAG. Se pueden usar si la depuración se hace por USB
  Serial/JTAG, como será el caso. Si algún día hace falta JTAG externo,
  hay que reasignar.

Asignación propuesta (en `firmware/esp32c3-node/tacmag_config.h`):

| Función | GPIO | Notas |
| --- | ---: | --- |
| LED WS2812B (DIN) | 10 | pin libre sin funciones especiales |
| Toque (salida TTP223) | 3 | ADC1 por si se prueba medida analógica |
| Vecino norte (datos) | 6 | open-drain emulado + pull-up externo |
| Vecino este (datos) | 7 | idem |
| Vecino sur (datos) | 0 | idem |
| Vecino oeste (datos) | 1 | idem |
| Medida raíl 5 V (opcional) | 4 | ADC1 con divisor resistivo |
| Reserva | 5 | ADC2/JTAG; no usar para analógico fiable |

Incertidumbres a verificar con la placa concreta que llegue:

- Las SuperMini son clones de muchos fabricantes: confirmar serigrafía,
  pin del LED azul y que `5V` es entrada/salida de VBUS sin diodo que
  impida alimentar la placa desde el pin `5V`.
- Corriente máxima del regulador de 3,3 V de la placa (suele ser un
  regulador pequeño): el esclavo se alimenta por `5V` y usa su propio
  regulador; no alimentar esclavos desde el `3V3` del maestro.
- Si el clon expone GPIO20/21 como TX/RX y si la grabación por USB-C
  funciona con "USB CDC On Boot" activado.
- Tensión real del pin `5V` cuando la placa se alimenta por USB (caída en
  el cable y en cualquier diodo de protección).

## Alimentación y protección

- Raíl común de **5 V** entre piezas (contactos `+` duplicados) y masa
  común. Cada placa regula sus 3,3 V localmente. El WS2812B se alimenta
  también a 5 V; su entrada de datos acepta lógica de 3,3 V en la práctica
  (a verificar: la hoja de datos pide 0,7·VDD ≈ 3,5 V; si un LED concreto
  falla, bajar su alimentación a ~4,5 V con un diodo o usar un conversor
  de nivel).
- El maestro se alimenta por USB-C. El esclavo recibe 5 V del maestro por
  el cable de unión. **No conectar el USB del esclavo a la vez** en la
  primera prueba: dos fuentes de 5 V en paralelo pueden pelearse y
  realimentar el puerto del ordenador.
- Protección mínima por pieza: fusible rearmable (polyfuse) de ~500 mA en
  la entrada de 5 V del esclavo, condensador de 100 µF + 100 nF cerca del
  LED, resistencia serie de 330 Ω en DIN del WS2812B.
- Datos de vecino: pull-up de 4,7 kΩ a 3,3 V en cada lado y resistencia
  serie de 100–220 Ω entre el GPIO y el contacto. La serie limita la
  corriente si un contacto toca donde no debe y da algo de protección ESD;
  los contactos expuestos se tocan con los dedos.
- Ojo con la **realimentación por los datos**: si una pieza sin energía
  queda unida a otra encendida, los pull-ups y las protecciones internas
  del GPIO pueden alimentar parcialmente su raíl de 3,3 V. Con la
  resistencia serie el efecto se limita, pero hay que comprobar que una
  pieza sin maestro no se enciende "a medias" ni responde: es una regla
  del producto, no solo un detalle eléctrico.
- Corriente del LED: un WS2812B a blanco máximo ronda 60 mA. El firmware
  limita el brillo a 96/255 por defecto. Con cinco piezas y brillo alto, el
  USB del ordenador (500 mA) se queda corto: usar cargador de 5 V/2 A o
  fuente con límite de corriente para las pruebas de alimentación.

## Cableado paso a paso: dos piezas

Material por pieza: placa ESP32-C3 SuperMini, LED WS2812B (o un trozo de
tira recortado), módulo TTP223, resistencias (330 Ω, 4× 4,7 kΩ,
4× 100–220 Ω), condensadores (100 µF, 100 nF), polyfuse 500 mA (esclavo),
cables.

En cada pieza:

1. `3V3` de la placa → VCC del TTP223. `GND` → GND del TTP223.
   Salida del TTP223 → GPIO3.
2. `5V` de la placa → VCC del WS2812B. `GND` → GND del WS2812B.
   GPIO10 → resistencia 330 Ω → DIN del WS2812B.
   Condensadores 100 µF y 100 nF entre VCC y GND del LED, cerca de él.
3. Por cada lado de vecino que se vaya a usar (en la prueba de dos piezas,
   un lado por placa): GPIO del lado → resistencia serie 100–220 Ω →
   contacto `D`; y pull-up 4,7 kΩ entre ese GPIO y `3V3`.
4. En el esclavo: el `5V` que llega del maestro entra a través del
   polyfuse antes de llegar al pin `5V` de su placa.

Unión entre maestro (lado este, GPIO7) y esclavo (lado oeste, GPIO1),
simulando el borde `+ D GND D +`:

| Maestro | Esclavo | Notas |
| --- | --- | --- |
| `5V` | `5V` (vía polyfuse) | los dos contactos `+` en el producto final |
| GPIO7 vía serie | GPIO1 vía serie | datos `D`; en el producto, duplicado |
| `GND` | `GND` | masa común, imprescindible |

Solo tres cables para la primera prueba. El segundo `D` y el segundo `+`
del borde simétrico se prueban cuando haya contactos físicos.

Antes de conectar la alimentación: revisar con el multímetro que no hay
cortocircuito entre `5V` y `GND` en ninguna pieza, y que el TTP223 está a
3,3 V y no a 5 V.

## Firmware

- `firmware/common/`: codec del protocolo v0 en C99 portable, con tests.
- `firmware/esp32c3-node/`: sketch Arduino del nodo. Mismo código para
  maestro y esclavo; el rol se fija con `TACMAG_IS_MASTER` en
  `tacmag_config.h` antes de grabar cada placa.
- El maestro actual es una demo mínima (toque en un esclavo → cambia su
  color; toque en el maestro → cambia el suyo). Lua va encima después.
- Detalles de compilación y qué no está verificado: `firmware/README.md`.

## Plan de pruebas en orden

1. **Una placa sola, sin nada conectado**: grabar firmware esclavo y
   maestro; comprobar consola serie por USB y que no entra en modo
   descarga al resetear.
2. **LED solo**: orden local de color; verificar que DIN a 3,3 V funciona
   con el LED concreto y que el límite de brillo actúa.
3. **Toque solo**: TTP223 con el dedo y a través de una lámina de plástico
   de 1–3 mm; falsos toques al agarrar la placa; calibración al encender
   sin tocar.
4. **Dos placas, solo datos y masa** (cada una con su USB, sin unir 5 V):
   `HELLO`/`HEARTBEAT` en consola, vecino detectado, toque en el esclavo
   cambia su color por orden del maestro. Medir errores de trama.
5. **Dos placas, esclavo alimentado por el maestro** (sin USB en el
   esclavo): arranque al unir, comportamiento al separar y volver a unir
   en caliente, tensión en el esclavo, calentamiento, resets.
6. **Regla de oro**: esclavo solo, sin maestro ni USB: no se enciende, no
   responde al toque, no hace nada. Y unido a una pieza encendida sin
   energía propia, tampoco se realimenta "a medias".
7. **Tres en línea**: el toque del extremo llega al maestro por reenvío;
   la orden de luz vuelve por el mismo camino; deduplicación sin tormentas.
8. **2×2**: bucles de reenvío controlados, descubrimiento de los cuatro
   lados, tiempos toque→luz.
9. **Contactos e imanes**: recién aquí, pogo pins/láminas e imanes,
   flexión, microcortes, suciedad, polaridad simétrica `+ D GND D +`.
10. **Batería en el maestro** y medida de consumo real por estado.

## Riesgos eléctricos principales

- Realimentación entre piezas por datos o por USB simultáneo.
- Caída de tensión y resets al conectar en caliente (condensadores,
  polyfuse y arranque suave lo mitigan; medirlo).
- DIN del WS2812B justo de nivel con lógica de 3,3 V.
- Corriente por contacto al crecer la malla: los contactos `+` duplicados
  ayudan, pero hay que medir calentamiento y caída por salto.
- ESD y cortocircuitos en contactos expuestos tocados con los dedos.
- El regulador de 3,3 V de los clones SuperMini puede ser débil; el
  maestro con Wi-Fi encendido es el caso peor.

## Checklist de compra final (antes de pedir)

- [ ] 5× ESP32-C3 SuperMini USB-C (confirmar serigrafía y que `5V` admite
      alimentación externa).
- [ ] **5× módulo táctil TTP223** (nuevo: el C3 no tiene tacto propio) +
      repuestos.
- [ ] Tira o módulo WS2812B recortable, 5 V.
- [ ] Resistencias: 330 Ω, 4,7 kΩ, 100–220 Ω (lote surtido sirve).
- [ ] Condensadores 100 µF y 100 nF.
- [ ] Polyfuses ~500 mA.
- [ ] Placa perforada/protoboard, cables Dupont, estaño.
- [ ] Cargador/fuente 5 V ≥ 2 A (o fuente de laboratorio con límite).
- [ ] Después, si el enlace funciona: imanes, pogo pins, difusor/carcasa,
      batería y módulo de carga para el maestro.
