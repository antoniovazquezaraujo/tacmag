# TacMag · esquema eléctrico de banco B0

**Propuesta para revisión cruzada, no validada en placa; no fabricar PCB ni conectar sin comprobar los pines y las tensiones.** Está pensada para montar una Pico 2 y dos WeAct BluePill Plus CH32V203C8T6 de desarrollo, en línea. No incluye una celda de batería ni la pasarela USB-C: ambas requieren un ensayo independiente. No cambia el protocolo ni el diseño de 25 × 25 × 10 mm.

- [Guía visual de montaje](guia-conexiones.pdf), empezar por aquí.
- [Plano eléctrico completo](plano-electrico.pdf), con redes de conexión y terminales.
- `tacmag-banco.kicad_pro`: abrir junto a `tacmag-banco.kicad_sch` en KiCad. Se incluye la biblioteca de símbolos de cabecera y adaptadores; **los números de las WeAct son las etiquetas impresas, no números de patilla del microcontrolador**. Los números de la Pico, los integrados auxiliares y el WS2812B-V6 (encapsulado 5050) sí son físicos; no corresponden a la numeración de las cabeceras de módulos LED. No hay huellas ni layout de PCB.
- `generar_esquema.py`: regenera el esquema y la biblioteca, y comprueba la conectividad exportada por KiCad.

## 1. Montaje y alimentación

Fuente de banco de **5,00 V CC, con corriente limitada**, y masa común. Probar primero una sola placa, con límite inicial bajo y aumentarlo únicamente si se verifica el consumo; después dos y tres. Los fusibles rearmables de 500 mA son candidatos, no sustituyen el límite de corriente; medir la corriente e intensidad de arranque. Apagar antes de cambiar cables; no hacer todavía pruebas de conexión en caliente. No usar baterías ni conectar una segunda alimentación al bus.

Las tres ramas salen de la misma fuente; cada una tiene su fusible. En la Pico 2, el raíl protegido pasa por D1 Schottky hasta **VSYS físico 39**, respetando A (ánodo hacia 5 V) y K (cátodo hacia VSYS). Así se utiliza el OR de diodos recomendado por Raspberry Pi cuando se conecta su USB para depuración, sin unir su VBUS al bus. **Conectar el USB de la Pico solo cuando el banco esté operativo y quitarlo antes de apagar la fuente.** Para programación aislada, retirar los demás cables y alimentar exclusivamente por USB. En las WeAct entrar por la cabecera marcada 5V y GND; no conectar a la vez su USB ni la salida de alimentación del WCH-LinkE. Confirmar revisión de placa, pinout y qué cable del programador alimenta antes de usarlo. No llevar los 5 V a ninguna entrada GPIO/ADC.

| Concepto | Pico 2 (M) | WeAct S1 | WeAct S2 |
|---|---|---|---|
| Entrada alimentación | VSYS 39 vía D1 | 5V | 5V |
| Masa | GND 38 | G | G |
| 3,3 V locales (salida) | 3V3 OUT 36 | 3V3 | 3V3 |
| Enlace este | GP3, físico 5 → D12 | PA2 → D23 | sin cable |
| Enlace oeste | sin cable | PB0 → D12 | PB0 → D23 |
| LED | GP6, físico 9 | PA8 | PA8 |
| Tacto | GP26 / ADC0, físico 31 | PA1 | PA1 |
| Medida raíl 5 V | No se usa | PA4 | PA4 |

No unir los raíles 3V3 locales entre sí. Las posiciones norte/oeste/este/sur restantes son independientes y se dejan sin cable en este banco. La WeAct debe ser la variante CH32V203C8T6 sin flash SPI opcional ocupando PA4.

## 2. Datos D

Topología: **M este — D12 — S1 oeste; S1 este — D23 — S2 oeste.** Es un solo hilo bidireccional por enlace, más GND común y alimentación distribuida. No unir directamente TX y RX: el HAL usa el TX en modo half-duplex de un hilo.

Cada extremo lleva el mismo acondicionamiento: pin MCU y resistencia pull-up 10 kΩ a 3V3 local → conmutador bilateral con protección al apagar → serie 1 kΩ → contacto D. El pull-up permanece **antes** del conmutador. Se propone TMUX1511PWR (TSSOP14), que especifica protección de las señales con VDD=0 hasta 3,6 V y entradas bidireccionales. No es una selección de producción ni protección frente a poner accidentalmente 5 V en D. El supervisor de 2,93 V controla SEL, con pull-down 100 kΩ y desacoplos de 100 nF. Los canales sin uso tienen SEL a masa y los terminales de señal sin conectar.

En banco, el TLV809EA29DCKR (SC70) habilita solo los conmutadores; **no unir su salida push-pull al botón NRST/RUN de las placas**. El reset de las placas se conserva. Aplicar la supervisión del reset en el diseño final con la interfaz y salida adecuadas. TLV803E es de drenador abierto y no debe sustituirse sin rediseñar su salida.

| Componente | Referencia de patillas |
|---|---|
| TMUX1511PWR (cada placa) | VDD 14, GND 7; S2/D2/SEL2 = 5/6/4 (E); S4/D4/SEL4 = 12/11/13 (O); S1/D1/SEL1 = 2/3/1; S3/D3/SEL3 = 9/8/10 |
| TLV809EA29DCKR | 1 GND, 2 RESET (alto cuando la alimentación está estable), 3 VDD |
| SN74LVC1T45DBV | 1 VCCA (3,3 V), 2 GND, 3 A (GPIO LED), 4 B (salida), 5 DIR (3,3 V, A→B), 6 VCCB (5 V) |

Integrados pequeños: utilizar adaptadores **ya soldados** de TSSOP14 / SC70 / SOT23-6 con pinout correspondiente al encapsulado. No comprar todavía referencias de tamaño final. Si no se consiguen módulos adaptadores adecuados, aplazar el ensayo de tres placas hasta montar y revisar la protección con ayuda de un técnico; no sustituirla por un módulo I2C genérico sin verificar sus especificaciones.

## 3. LED, tacto y raíl

- WS2812B-V6 (5050): patillas físicas según ficha Worldsemi: 1 VDD (5 V local), 2 DOUT (sin conectar), 3 VSS (GND), 4 DIN (señal después de 330 Ω). Alimentar a 5 V local y masa, no por GPIO ni 3V3. El conversor de nivel SN74LVC1T45 (DIR alto) es una propuesta para evitar depender del umbral de entrada del LED de la tira; admite aislamiento con una alimentación a masa. Colocar 100 nF junto a cada alimentación del conversor, 330 Ω en serie cerca del DIN, 100 µF polarizado (≥10 V) y 100 nF cerámico junto al LED. Para el prototipo se puede usar un módulo o tramo de tira ya montado: sus terminales o pads pueden tener otro orden. Conectar exclusivamente por las etiquetas +5V, GND, DIN y DOUT del módulo/tira concreto y comprobar sentido de datos y orientación; DOUT queda sin conectar. No trasladar los números físicos del encapsulado 5050 a la cabecera. La resistencia de 100 kΩ a masa en cada lado del traductor mantiene nivel definido durante el arranque. El consumo máximo del V6 adoptado es 36 mA; una tira de otra revisión puede llegar a 60 mA.
- Electrodo de cinta de cobre pegado debajo del difusor y eléctricamente aislado de los dedos; un hilo corto hasta GP26 o PA1 directamente para el primer ensayo. Sin conectar a masa. El HAL de la Pico utiliza descarga y pull-up interno; la resistencia de 1 MΩ es una variante de ensayo que requeriría recalibración. El TTP223 es una alternativa futura y requiere adaptar el firmware, no es intercambiable directamente con el electrodo. Mantener el cobre como primera aproximación; si aparece una sombra, probar marco perimetral o película ITO más adelante. Medir sensibilidad y uniformidad con el mismo LED antes de elegir.
- Cada WeAct: divisor del 5 V **protegido** con 47 kΩ a PA4 y 47 kΩ de PA4 a GND (1 %), 10 nF de PA4 a GND. A 5 V deben medirse ~2,5 V en PA4; el firmware utiliza esta medida para la guarda de raíl. No conectar PA4 a 5 V directamente.

## 4. Secuencia de prueba

1. Contrastar las etiquetas de la placa real, montar un único circuito y comprobar continuidad y ausencia de cortos entre 5 V/GND y 3V3/GND.
2. Con la fuente apagada, grabar cada placa por separado según sus guías ([Pico 2](../../firmware/rp2354-master/pico/README.md), [WeAct](../../firmware/ch32v203-node/ch32/README.md)). Después retirar la alimentación del programador y reconectar según el plano.
3. Aplicar 5 V con corriente limitada; medir 3,3 V local, PA4 ~2,5 V en las WeAct y salida PG estable. Si no coincide, apagar e investigar, no conectar otro nodo.
4. Tener presente el **bloqueo de brillo del maestro**: la versión actual de Pico no activa `hal.bench_power`; sin fuente anunciada por la malla, queda `brightness_limit=0`. Para el ensayo de banco se necesita una compilación específica de diagnóstico con esa opción activa (solo banco, no alterar el comportamiento por defecto del producto). En ese modo limitar las pruebas a colores/brillos bajos y no confundirlo con la negociación de energía de la pasarela. Mantener la guarda de tensión de las WeAct habilitada al montar el divisor PA4.
5. Validar LED y tacto por separado, después D12 con dos placas encendidas y una masa común; comprobar con osciloscopio o analizador lógico el reposo a 3,3 V y las tramas 19200 8N1. Después añadir D23 y S2, verificar que un toque lejano llega al maestro y una orden de luz vuelve por S1.
6. La prueba de realimentación de una placa apagada es posterior, con instrumentación y alimentación controlada. Verificar que PG cae, D queda aislado, la placa no luce ni arranca parcialmente y no hay tensión indebida en sus raíles. No afirmar que esto ya está validado.

## 5. Qué queda para el producto final

Esquemas reales del RP2354A, CH32V203C8T6 y pasarela USB-C, eFuse/OR de fuentes y ESD, pines de servicio, reset supervisado, carga de batería si procede, conectores magnéticos, huellas, PCB y ERC/DRC de producción. Revisar la polarización y protección de los D ante cortocircuitos y ESD; este banco solo replica la topología de datos a 3,3 V. No se ha seleccionado el difusor negro ni se ha probado su tacto; no se ha construido el circuito ni medido autonomía, respuesta eléctrica o térmica.

Fuentes primarias: [Pico 2 pinout y ficha](https://www.raspberrypi.com/documentation/microcontrollers/pico-series.html), [esquema WeAct V1.1](https://github.com/WeActStudio/WeActStudio.BluePill-Plus-CH32/tree/master/HDK), [TMUX1511](https://www.ti.com/lit/ds/symlink/tmux1511.pdf), [TLV809E](https://www.ti.com/lit/ds/symlink/tlv809e.pdf), [SN74LVC1T45](https://www.ti.com/lit/ds/symlink/sn74lvc1t45.pdf), [Worldsemi WS2812B-V6, V1.1, p. 2 (ficha del fabricante alojada en TME)](https://www.tme.eu/Document/7678192c635b059e68dd9fc5429c91b1/WS2812B-V6%2BV1.1_EN_.pdf). Las asignaciones de pines corresponden al HAL actual en el repositorio. Reconciliar los esquemas históricos de reset y aislamiento con los componentes definitivos.

## Comprobaciones de fichero

```sh
cd hardware/banco
python3 generar_esquema.py
kicad-cli sch export netlist --format kicadxml -o /tmp/banco.xml tacmag-banco.kicad_sch
python3 generar_esquema.py --check-netlist /tmp/banco.xml
kicad-cli sch erc --exit-code-violations tacmag-banco.kicad_sch
kicad-cli sch export pdf -o plano-electrico.pdf tacmag-banco.kicad_sch
python3 generar_guia.py
```

El ERC y la comprobación de netlist verifican el documento, no el circuito físico. Las banderas PWR_FLAG solo declaran los raíles alimentados a KiCad; no son piezas.
