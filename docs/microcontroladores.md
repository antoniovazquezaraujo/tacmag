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
