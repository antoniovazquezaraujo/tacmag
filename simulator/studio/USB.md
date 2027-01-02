# TacMag Studio · instalación local por USB

## Uso y límites

Este cliente conecta directamente desde el navegador al USB CDC de la
pasarela TacMag. No usa servidor, IA, cuenta, token ni acceso remoto. Solo
el paquete binario que produjo el simulador se transmite al dispositivo
elegido. El código Lua no se recompila ni se descarga de Internet.

- **PC, Web Serial:** navegador Chromium que ofrezca Web Serial, página
  HTTPS o localhost, permisos USB/serie y controlador CDC disponibles.
  Elegir la pasarela en el selector del navegador. Se filtra el VID/PID
  WCH 1A86:FE0C del SDK, pero esa pareja no es exclusiva de TacMag: se
  exige además una respuesta HELLO coherente antes de permitir operaciones.
- **Android, WebUSB experimental:** Chromium que ofrezca WebUSB, móvil
  con modo anfitrión USB/OTG y cable/adaptador de datos. El descriptor
  debe corresponder al SDK WCH empleado por TacMag: configuración 1,
  interfaz 0 CDC ACM (02/02/01), interfaz 1 CDC data (0A), bulk
  EP2 OUT y EP3 IN con 64 B. Se requieren permisos y que el navegador y
  sistema permitan reclamar ambas interfaces. Se configura CDC 115200
  8N1 y se exige HELLO; si hay un controlador ocupado, permiso bloqueado
  o descriptor diferente, se rechaza. No se toca otro dispositivo por
  buscar un camino alternativo.
- **Sin soporte comprobado físicamente:** no prometer funcionamiento
  en Android concreto, iOS/Safari, navegadores integrados, equipos
  corporativos o móviles sin USB anfitrión. Si no está disponible,
  exportar el paquete y usar el cliente Python existente en un PC con
  la pasarela conectada. La alimentación del móvil/OTG **no** garantiza
  alimentar toda la malla: emplear la alimentación USB protegida que
  corresponda, no puentear ni improvisar conexiones.

El descriptor es el de [usb_desc.c del SDK WCH b375bbb](https://github.com/openwch/ch32v20x/blob/b375bbb/EVT/EXAM/USB/USBFS/DEVICE/SimulateCDC/User/USB_Device/usb_desc.c).
Los comandos CDC se corresponden con la implementación del SDK y
el adaptador `firmware/ch32v203-node/ch32/usb_gateway.c`. Protocolo en
`scripts/tacmag_usb.py`, `firmware/common/tacmag_protocol.h` y
`firmware/rp2354-master/tacmag_files.c`.

## API JavaScript (desde ui.mjs)

```js
import {connectUsb,usbCapabilities,inspectPackage} from "./usb.mjs";

const {secureContext,serial,webusb} = usbCapabilities();
// En el manejador directo del botón "Elegir dispositivo":
const controller = new AbortController();
const link = await connectUsb({transport:"serial",signal:controller.signal});
// Alternativa experimental, botón independiente: transport:"webusb".
const {gateway,master} = link; // números uint32, mostrar al usuario
const entries = await link.catalog();
// entries: [{index,id,version,size,active}]

// Tras comprobar que la revisión de editor es la misma que se probó
// con éxito en el WASM y que el usuario confirma ese maestro y paquete:
const info = await inspectPackage(testedBytes);
// {id,size,sha256}; muestra ID, tamaño, SHA y destino antes de instalar.
const result = await link.install(testedBytes,{
  signal: controller.signal,
  onProgress: ({sent,total}) => renderProgress(sent,total)
});
// result: {...info,entry,catalog}; catálogo y SHA de flash comprobados.
// No llama ACTIVATE.

// En otro botón y tras confirmar explícitamente:
const updatedCatalog = await link.activate(result.id);
// Recuperar y verificar SHA del paquete instalado:
const exactBytes = await link.get(result.entry.index);
// Finalmente, desconectar:
await link.close();
```

Cada método público permite `{signal}`. El selector debe abrirse desde
un gesto real del usuario; no usa `getPorts` ni `getDevices`, permisos
persistentes, reconexión automática, ni intenta seleccionar otros
puertos. Las operaciones son exclusivas por sesión, y antes de empezar
se verifica de nuevo la pareja pasarela/coordinador elegida. No se
cambia de maestro automáticamente. Si se ha modificado el editor tras
la prueba, no enviar su nuevo contenido: volver a probar primero.

**Actualizar una app activa puede volver a ejecutarla.** El firmware
actualiza y lanza la candidata cuando coincide con la app que ya está
activa. Por eso el cliente rechaza por defecto que `install()`
sobrescriba el ID activo, aunque sean los mismos bytes. Si se quiere
permitir, la UI debe explicarlo y solicitar autorización específica
antes de usar `allowActiveUpdate:true`. No es necesaria esa opción para
instalar una app nueva o actualizar otra que no esté activa.

El envío es stop-and-wait: BEGIN con longitud y SHA-256 de los bytes
exactos; DATA de hasta 40 bytes, con offset validado en cada resultado;
END solo al completar el total. Cada reintento conserva sesión/offset y
usa una secuencia de enlace nueva. Se descartan respuestas ajenas o
tardías; la cabecera de paquete y su SHA-256 interior se verifican antes
de escribir. Tras END, se comprueban catálogo, longitud y SHA de la
copia instalada. La descarga recupera todos los bytes por fragmentos
y vuelve a calcular SHA.

Cancelar durante BEGIN/DATA intenta FILE_CANCEL con la misma sesión.
Si se pierde el enlace, la sesión del firmware caduca en 15 segundos.
Después de transmitir END o ACTIVATE no existe garantía de deshacer:
si se pierde respuesta el resultado puede estar ya en flash. La UI
debe comunicarlo y pedir volver a consultar el catálogo, no indicar
falsamente que se ha revertido. No desconectar durante escritura de
flash si se puede evitar.

## Pruebas

```sh
# Tests fake + prueba del cliente Web Serial contra firmware C emulado
# (la prueba C se marca omitida si no está compilado el arnés):
# Preparar tools/lua con Lua 5.4.7 oficial, igual que host-lua/Makefile.
make -C firmware/host-lua test_usb_mesh
node --test simulator/tests/studio-usb.test.mjs
python3 scripts/test_tacmag_usb.py
```

El test Web Serial usa primitivas Streams con un proceso C real que
emula la malla, no un puerto físico. El test WebUSB usa un descriptor y
endpoints simulados. Falta validar enumeración, permiso del navegador,
reclamación de interfaces, USB OTG, alimentación de banco, desconexión
y montaje con una pasarela y maestro reales.
