# Pasarela USB-C reversible

El maestro conserva las cuatro uniones magnéticas. El cable llega a una
pieza de **25 × 25 × 10 mm** en el perímetro. Puede alimentar la malla desde
un cargador y, con un PC, transportar paquetes Lua. La aplicación reside en
el maestro y continúa si queda alimentación al retirar la pasarela.

**Estado de prototipo.** Se ha comprobado el CAD nominal y el software en
ordenador. El circuito es una propuesta para revisar antes de diseñar la
PCB. Faltan ensayos con los dos chips, protección eléctrica y cable reales.

[Visor interactivo](../../3d/mecanismo.html?vista=4) ·
[OpenSCAD](../../cad/actual/usb.scad) ·
[Protocolo](protocolo-v0.md#extensión-de-aplicaciones-por-usb-c)

![Maestro central y entrada USB-C por un esclavo](../../3d/usb.png)

## Cómo colocar la pieza

La tapa identifica la cara de referencia. El norte y oeste son machos,
el este es hembra y el sur aloja el receptáculo. En el visor puedes retirar
la clavija, abrir la pieza y alternar entre el maestro aislado y la malla.

| Borde libre del píxel | Cara que acopla en la pasarela | Tapa | Salida del cable |
|---|---|---|---|
| Norte | Este, hembra | Abajo, volteo sobre la diagonal NO–SE | Este |
| Este | Oeste, macho | Arriba | Sur |
| Sur | Norte, macho | Arriba | Sur |
| Oeste | Este, hembra | Arriba | Sur |

Al voltear, las coordenadas pasan de (x, y, z) a (−y, −x, 10−z). El
acero a 3 mm queda a 7 mm y se enfrenta al imán norte. La fila
simétrica `+ GND D GND +` queda a 5 mm en ambos sentidos, con paso de
2,30 mm. La punta libre alcanza 1,75 mm y el pad está a 1,40 mm. El modelo
asentado representa una compresión de 0,35 mm.

La clavija de referencia tiene sobremolde de 12 × 16 × 6 mm y eje a
4,10 mm (5,90 al voltear). Quedan al menos **1,10 mm** sobre la mesa.
Las sondas comprueban la inserción nominal, el barrido de 15 mm frente
a la malla y los cuatro acoples. Hay que dejar libre la salida del cable.
La forma de la clavija, las tolerancias, la flexión del cable y la fuerza
de retención requieren pruebas físicas. Las cajas de componentes excluyen
patillas, soldaduras, pistas y parte de los pasivos de protección.

## Esquema funcional propuesto

```text
J1 USB-C
 CC1, CC2 ── controlador de puerto consumidor ── permiso y límite
 VBUS ── TVS ──┬── regulador 3V3 ── CH32V203 + cristal 8 MHz
               └── eFuse con arranque gradual y bloqueo inverso ── +5V malla
 D−, D+ ── ESD de baja capacidad ── USBFS del CH32
 GND ──────────────────────────────────────────────────────────── GND malla

CH32 ── UART semidúplex por lado ── aislamiento con Ioff y serie ── D del lado
PA4  ── divisor de medida del raíl de la malla
```

| Función de la pasarela CH32V203C8T6 | Conexión propuesta |
|---|---|
| USBFS DM / DP | PB6 / PB7 (42 / 43 en LQFP48), [hoja de datos WCH, tabla 3-1-1](https://www.hestore.eu/en/prod_getfile.php?id=17116#page=25) |
| Reloj | HSE 8 MHz, PLL a 96 MHz, USBFS dividido por dos en el SDK |
| Norte / este / oeste | PA9 USART1 / PA2 USART2 / PB0 UART4, 19200 8N1 |
| Sur | Solo receptáculo USB-C |
| Medida de raíl | PA4, divisor 47 kΩ / 47 kΩ según el HAL |

Las señales USB terminan en la pasarela. Cada D magnético es un enlace
TacMag. La placa debe limitar la corriente de entrada, aislar frente a
retornos a VBUS incluso con otra fuente activa y proteger contra cortos,
ESD y picos al conectar. La selección de controlador CC, eFuse, protección
de datos, desacoplos y umbrales sigue abierta. El maestro necesita pads de
servicio SWDIO, SWCLK, GND, referencia de tensión y acceso a RUN para
recuperación por depurador. CDC solo gestiona aplicaciones.

### Presupuesto de brillo

Cada entrada anuncia los mA netos que puede sostener por su ruta descontando
consumo local y márgenes. En banco se configuran al compilar. El valor de
fábrica es **0 mA** hasta validar la detección de corriente y los límites.
La conexión de datos depende de la configuración CDC y del estado de suspensión.
Un cargador puede aportar energía sin enumerar.

`sim/potencia.py` incluye `presupuesto_usb_ma(filas, cols, fuentes)`.
Cada fuente es una terna (fila, columna, mA netos). Se resuelve la red
con cada fuente por separado y se limita por caída de tensión y 0,5 A
de diseño para un único contacto útil por raíl. Para dos rutas de 90 y
50 mA se presupuestan 90 mA y quedan 50 si se retira la primera.
### Límite por ruta en el maestro

Para cada pasarela con anuncio vigente, el maestro recorre los enlaces
recíprocos entre píxeles. Cuenta el acoplamiento de entrada y busca la
distancia mínima a cada píxel alcanzable. Si la ruta no llega al propio
maestro, descarta esa fuente. Para la distancia más larga `h`, estima el
límite suponiendo que toda la carga está en el extremo.

```text
I_ruta (mA) = min(mA anunciados, 500, floor(800000 / (200 + 225 × h)))
```

El margen de 800 mV parte de 5 V y un mínimo de diseño de 4,2 V.
Se suponen 200 mΩ de fuente y cable, dos contactos de 100 mΩ por salto
y 25 mΩ de pistas de ida y vuelta por salto. Esta última cifra extrapola
linealmente la hipótesis de 20 mΩ para 20 mm. Hay que recalcularla con
el trazado real de la PCB de 25 mm. El modelo nodal conserva su hipótesis
histórica y aplica además esta cota para las entradas USB en rejilla.

Con once píxeles en línea y una entrada de 900 mA en un extremo, el
presupuesto estimado es de 299 mA. El maestro elige el mayor límite
individual y reserva 2 mA base y hasta 36 mA de LED por píxel conocido.
Recalcula al recibir un cambio de corriente, al procesar cambios del grafo
y al caducar un anuncio tras 4,5 s. Un enlace directo puede caducar antes.
Los anuncios tardíos y los límites de brillo se filtran según la
[secuencia y ventana de reinicio](protocolo-v0.md#extensión-de-aplicaciones-por-usb-c).

Son hipótesis de diseño. El firmware no mide la tensión ni garantiza que
la corriente se reparta según el cálculo. Tampoco cubre la transición
eléctrica durante la detección de una desconexión. Siguen pendientes los
limitadores físicos y la validación del reparto antes de sumar fuentes.

## Compilar y usar en banco

Usar las dependencias de [CH32](../../firmware/ch32v203-node/ch32/README.md)
y [Pico 2](../../firmware/rp2354-master/pico/README.md). La variante USB usa
SimulateCDC del SDK WCH (probado con b375bbb) sin ocupar USART2 con el
ejemplo serie. Los descriptores del SDK son de prototipo.

```sh
make -C firmware/ch32v203-node/ch32 USB=1
sh firmware/rp2354-master/pico/build.sh -DTACMAG_APP_FLASH=ON -DPICO_NO_PICOTOOL=1
```

La imagen USB queda en `build/usb-0/tacmag_usb.bin` dentro de `ch32`.
El parámetro `USB_MA` solo se debe ajustar al presupuesto neto ya garantizado
en el banco. Con cero y sin otra fuente anunciada, el maestro limita el brillo
a cero. La consola USB de la Pico 2 se usa para depuración.

**La opción TACMAG_APP_FLASH reserva y permite sobrescribir los últimos
280 KiB de flash.** Está desactivada de inicio. Verificar la capacidad de
la placa y que la región esté libre antes de usarla. El enlazador comprueba
que la imagen termina antes de esa región. En Pico 2 con SDK 2.2.0 y GCC
Arm 14.2 el binario de prueba con catálogo ocupa 244 440 bytes. Hay que
ajustar la definición de placa y confirmar el tamaño para el RP2354A final.

El cliente usa Python 3 y pyserial. El nombre del fichero Lua determina
el id. Un paquete v1 ya creado conserva su manifiesto y capacidades.

```sh
python3 scripts/tacmag_usb.py /dev/ttyACM0 instalar simulator/lua/intellilamp.lua --version 1.0.0
python3 scripts/tacmag_usb.py /dev/ttyACM0 activar intellilamp
python3 scripts/tacmag_usb.py /dev/ttyACM0 listar
python3 scripts/tacmag_usb.py /dev/ttyACM0 recuperar 0 copia.tacmag
```

Se admiten tres aplicaciones, cada una de hasta 64 KiB de fuente Lua.
El maestro recibe el paquete en RAM, revisa tamaño, SHA-256, versión y
manifiesto y escribe en una cuarta ranura libre. Las ranuras ocupan
68 KiB cada una. Dos sectores de 4 KiB alternan como directorio y guardan
la selección activa. Tras un reinicio se busca la generación válida más
reciente y se verifican sus paquetes. Si falla la ejecución de la aplicación
seleccionada, el servicio sigue disponible. Si falla el guardado de una
activación, se recupera la selección anterior o se detiene Lua si no la hay.
Esto no revierte acciones ya realizadas por el código de inicio.

Con almacenamiento de aplicaciones habilitado, IntelliLamp arranca de
fábrica solo si toda la región está borrada. Si contiene datos y ambos
directorios son inválidos, el maestro espera en modo de recuperación sin
ejecutar Lua y permite reinstalar por USB. Solo el coordinador ejecuta Lua. Al separarse los maestros,
cada uno conserva su catálogo y reinicia su propia aplicación.

La comprobación de integridad no autentica al remitente. El prototipo
presupone acceso físico de confianza. Los borrados y escrituras de flash
son síncronos y pueden retrasar la atención de enlaces. Hay que medir la
pérdida de tramas durante END y la latencia en una malla cargada.

## Repetir las pruebas

```sh
python3 cad/actual/analisis_mecanica.py --strict
python3 3d/actualizar_cotas.py --check
node --test 3d/tests/*.test.js simulator/tests/*.test.js
python3 sim/potencia.py --selftest
python3 scripts/pinmux_check.py --self-test
for suite in tests ch32v203-node rp2354-master host-sim robustez host-lua
do
  make -C firmware/$suite test || exit 1
done
python3 scripts/test_tacmag_usb.py
```

El último ensayo usa el cliente Python y el firmware C con transporte
por tuberías. El arnés simula pérdidas, duplicados, corrupción, dos
orígenes, dos maestros, retirada de fuentes, cambio de coordinador y
escrituras truncadas. Queda por probar en placa la enumeración USB,
la negociación de corriente, el bloqueo inverso, el reparto y caída de
tensión, la conexión en caliente y los reinicios durante escritura. Repetir
en las cuatro orientaciones con el maestro en el centro y registrar
sujeción, datos y alimentación antes de autorizar fabricación.
