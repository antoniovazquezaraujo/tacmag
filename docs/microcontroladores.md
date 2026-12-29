# Microcontroladores para maestro y esclavo

Objetivo: elegir chips que quepan en una pieza inicial de aproximadamente
2×2 cm, con LED RGB, electrodo capacitivo, imanes y contactos laterales.

## Requisitos

### Esclavo

- Firmware fijo: tacto, LED PWM, vecinos por cuatro lados, reenvío de
  mensajes, animaciones primitivas y energía.
- Necesita varios GPIO, temporizadores, UART/serie por hardware o software,
  entrada analógica o capacitiva y consumo bajo.
- No necesita radio ni ejecutar Lua.
- Debe ser barato porque habrá muchos.

### Maestro

- Todo lo del esclavo más batería/carga, Wi-Fi/Bluetooth, intérprete Lua en
  sandbox, almacenamiento de aplicaciones y pasarela al móvil.
- Necesita más RAM/flash y mejor CPU.
- Habrá pocos, así que puede costar más.

## Candidatos a evaluar

| Rol | Familia | Ventajas | Riesgos |
| --- | --- | --- | --- |
| Maestro | ESP32-S3 | Wi-Fi/Bluetooth, mucha RAM/flash, ecosistema enorme, Lua viable | Consumo y tamaño de módulo; antena necesita espacio |
| Maestro | ESP32-C3 | Más pequeño/barato que S3, Wi-Fi/Bluetooth LE | Menos RAM/CPU; revisar Lua y concurrencia |
| Esclavo | RP2040 | Barato, muchos GPIO, PIO útil para serie/PWM, buen ecosistema | Sin radio; consumo no es el más bajo; necesita flash externa |
| Esclavo | STM32G0/C0 | Pequeño, bajo consumo, UART/timers, versiones con touch | Ecosistema menos amable; disponibilidad/precio según modelo |
| Esclavo | CH32V003 | Muy barato y pequeño | Pocos GPIO/RAM; herramientas menos maduras |
| Esclavo | ATtiny moderno | Simple, bajo consumo, touch en algunos modelos | RAM/flash justas para protocolo y animaciones |

No dar ninguno por elegido sin comprobar precio, disponibilidad, encapsulado,
consumo real, número de pines útiles y facilidad de soldadura/prototipado.

## Prototipo físico inicial

No empezar miniaturizando. Primera prueba con placas de desarrollo o PCB
grandes y feas, de tres a cinco piezas, para validar:

1. Contactos laterales simétricos `+ D GND D +` e imanes.
2. Corriente, caída de tensión y calentamiento al alimentar vecinos.
3. Serie entre vecinos con errores, reintentos y deduplicación.
4. Detección de vecino y orientación al conectar/desconectar en caliente.
5. Toque capacitivo a través de la carcasa/difusor.
6. Brillo, consumo y autonomía con batería del maestro.
7. Flexión/folding sin perder contacto ni reiniciar píxeles.
8. Tamaño real cómodo para dedo: confirmar 2×2 cm.

## Decisión pendiente

Elegir pareja maestro/esclavo tras comparar:

- coste por esclavo en volumen;
- tamaño de encapsulado y antena del maestro;
- consumo en reposo y con LED;
- facilidad de firmware en Rust/C;
- disponibilidad en España/UE;
- si conviene mismo chip para ambos por simplicidad aunque el esclavo salga
  algo más caro.

## Decisión inicial: mismo chip para maestro y esclavo

Para empezar se usará el mismo microcontrolador en maestro y esclavos.
Simplifica PCB, firmware, herramientas, repuestos y depuración. El esclavo
llevará la radio apagada y solo ejecutará el firmware fijo de nodo; el
maestro activará Wi-Fi/Bluetooth, batería y Lua.

Candidato inicial: **ESP32-C3**.

Motivos:

- barato y fácil de encontrar en módulos y placas de desarrollo;
- Wi-Fi y Bluetooth LE para el maestro;
- CPU RISC-V y memoria suficiente para probar Lua en el maestro;
- GPIO/PWM/UART/ADC suficientes para LED, tacto y cuatro vecinos;
- ecosistema ESP-IDF/Arduino amplio;
- mismo firmware base para todos los píxeles.

Riesgos a validar:

- RAM y concurrencia Wi-Fi + Lua en el maestro;
- consumo del esclavo con radio apagada;
- espacio de antena dentro de 2×2 cm;
- número de pines útiles sin conflictos de arranque;
- tacto capacitivo fiable con el periférico disponible o por ADC/software.

Si el ESP32-C3 se queda corto en el maestro, el plan B es ESP32-S3 para
maestro y mantener C3 en esclavos, aceptando dos variantes.

## Lista inicial de prototipo feo

Para tres a cinco piezas grandes, sin miniaturizar:

- 5 placas de desarrollo ESP32-C3 o módulos equivalentes.
- LED RGB direccionable o LED RGB con PWM por pieza.
- Electrodo capacitivo: placa de cobre/PCB bajo difusor translúcido.
- Imanes pequeños de neodimio por lado.
- Contactos laterales: pogo pins o láminas elásticas, cinco por lado en
  orden simétrico `+ D GND D +`.
- Fuente USB/batería para el maestro, regulador 3,3 V por pieza si hace
  falta y protección/limitación de corriente por arista.
- Resistencias serie y protección ESD en líneas de datos expuestas.
- Condensadores locales para conexión en caliente.
- Carcasa impresa o metacrilato difusor para probar tacto y luz.

Primera prueba: dos piezas que se reconocen, se alimentan y se envían un
toque; después tres en línea y un 2×2.
