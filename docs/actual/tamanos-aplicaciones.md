# Informe de tamaño de las aplicaciones TacMag

**Fecha:** 2 de enero de 2027. Medición sobre los 17 ejemplos ejecutables
de Studio, incluida la versión anterior de Invaders con explosión expansiva.
La revisión posterior de efectos (impacto local y destello de salida)
simplifica ese ejemplo; los valores siguientes conservan la medición original.
La PR 41 contiene la API de fotogramas RGB y estas pruebas.

## Conclusión

Las aplicaciones **no se están haciendo demasiado grandes**. El mayor
paquete, Invaders, ocupa **6.643 bytes (6,49 KiB)**, apenas el 9,94 % del
máximo permitido. Los 17 paquetes juntos suman **41.762 bytes (40,78 KiB)**.
No hace falta recortar funciones ni comprimir Lua por ahora.

Hay, sin embargo, una limitación importante: el firmware actual permite
instalar **solo tres aplicaciones simultáneas**, independientemente de
lo pequeñas que sean. Es una decisión del almacén de flash, no una
limitación de tamaño de las aplicaciones.

## 1. Medidas por aplicación

La fuente es el fichero Lua en UTF-8. El paquete se ha generado con el
motor C/Lua real de Studio: incluye la fuente, el manifiesto, la versión
y el SHA-256. El pico RAM se ha medido por aplicación en el intérprete
Lua del arnés nativo x64, no en el RP2354 físico. Las instrucciones se
cuentan aproximadamente en bloques de 100 del hook de Lua.

| Aplicación | Fuente (B) | Paquete (B) | Pico RAM Lua (B) | Máx. instrucciones/evento |
|---|---:|---:|---:|---:|
| IntelliLamp | 341 | 549 | 20.041 | <100 |
| Luz a la derecha | 417 | 630 | 19.379 | <100 |
| Forma viva | 605 | 811 | 35.250 | 100 |
| Contador | 771 | 973 | 20.111 | <100 |
| Reloj | 1.247 | 1.444 | 29.766 | <100 |
| Tres en raya | 1.331 | 1.542 | 38.850 | 300 |
| Dado | 1.417 | 1.612 | 41.930 | 200 |
| Semáforo | 1.409 | 1.613 | 38.940 | 200 |
| Metrónomo de malla | 1.624 | 1.839 | 37.054 | <100 |
| Temporizador de malla | 1.910 | 2.130 | 38.210 | 100 |
| Dibujo | 2.014 | 2.213 | 41.230 | 200 |
| Ambiente | 2.383 | 2.586 | 51.100 | 700 |
| Mezclador RGB | 2.690 | 2.899 | 34.016 | <100 |
| Letras | 3.452 | 3.651 | 75.105 | 2.200 |
| Simon | 4.774 | 4.971 | 53.505 | 600 |
| Snake | 5.459 | 5.656 | 81.896 | 800 |
| Invaders (3×4) | 6.440 | 6.643 | 49.045 | 700 |
| Invaders (7×5) | mismo | mismo | 54.214 | 2.000 |
| **Total (17 aplicaciones)** | **38.284** | **41.762** | — | — |

Invaders aparece dos veces únicamente para comparar dos tamaños de malla;
hay un solo paquete. Las seis aplicaciones del laboratorio de un solo
píxel son todavía experimentos de interacción en JavaScript y no se
cuentan como aplicaciones Lua instalables.

No se suman los picos RAM porque el maestro ejecuta una aplicación Lua
a la vez. El máximo observado fue Snake: 81.896 bytes (79,98 KiB),
un 41,7 % del límite de 192 KiB del intérprete. Quedan unos 112 KiB de
margen dentro de ese presupuesto. En las pruebas de eventos el mayor
consumo observado fue Letras, unas 2.200 de las 20.000 instrucciones
permitidas por evento (11 %). Ningún ejemplo agotó los presupuestos ni
registró rechazos de memoria o errores durante el ensayo.

## 2. Memoria flash del maestro

El RP2354A previsto dispone de 2 MiB de flash. Con la opción de montaje
`TACMAG_APP_FLASH=ON`, el diseño reserva los últimos 280 KiB para
aplicaciones, dejando 1.768 KiB disponibles para el firmware:

| Zona actual | Tamaño | Uso |
|---|---:|---|
| Directorios redundantes | 8 KiB | Metadatos de instalación |
| Cuatro ranuras de 68 KiB | 272 KiB | Tres aplicaciones y una ranura libre para actualización segura |
| **Total de almacén** | **280 KiB** | |
| Fuente máxima de una aplicación | 64 KiB | Lua UTF-8 |
| Paquete máximo v1 | 66.816 B | Manifiesto + fuente + cabecera |

Aunque nuestros 17 paquetes sumarían solo 40,78 KiB en bruto
(aproximadamente el 14,6 % de los 280 KiB), **no caben en número de
ranuras con la organización actual**. Al instalar, cada app ocupa
una ranura de 68 KiB, aunque solo necesite 1 KiB.

Una posible mejora futura consistiría en asignar sectores de 4 KiB
según el tamaño real de cada aplicación. Los 17 paquetes medidos
ocuparían aproximadamente 80 KiB de sectores, más los directorios
y una reserva transaccional para actualizar sin destruir el programa
anterior. Incluso dejando hasta 68 KiB para una actualización y
8 KiB de directorios, estaríamos en unos 156 KiB, dentro de los
280 KiB existentes. El número de entradas del catálogo y la selección
de programas también tendrían que ampliarse. Es una estimación de diseño,
no una implementación ni prueba de flash física.

## 3. Qué vigilar a partir de ahora

- **Tamaño del código:** medir automáticamente los paquetes cuando
  añadamos aplicaciones; no limitar funcionalidades mientras estén tan
  lejos de 64 KiB por fichero.
- **RAM Lua:** vigilar especialmente juegos, animaciones y mallas
  grandes. El presupuesto Lua no es la SRAM total del sistema: el
  RP2354 tiene 520 KiB y comparte memoria con firmware, protocolo,
  mapas, pilas y buffers. Solo el buffer de transferencia de paquetes
  admite 66.816 B. Medir el heap y el enlace del firmware completo
  en la placa real antes de fijar garantías de capacidad.
- **Almacén:** priorizar un catálogo flexible cuando queramos tener
  muchas aplicaciones instaladas y elegirlas desde el maestro. No
  cambiar el formato por una preocupación artificial por el tamaño.
- **Hardware:** medir memoria física, latencia y fiabilidad con la malla
  real; los picos del host no equivalen a los del microcontrolador ni
  representan todos los posibles casos de peor uso.

## 4. Método y reproducción

Para medir los tamaños exactos de la fuente y el paquete desde la raíz:

```sh
node scripts/medir-aplicaciones.mjs
node scripts/medir-aplicaciones.mjs --json
```

El script ejecuta cada ejemplo del catálogo y obtiene su paquete desde
el motor C/Lua compilado a WebAssembly. Se usa el manifiesto de ejemplo
y la versión 1.0.0; cambios de nombre o versión pueden variar unos bytes.

Para medir el pico RAM y las instrucciones se usó el arnés nativo
de Lua 5.4.7 y el firmware portable, con la geometría predeterminada de
cada app: 4 s de descubrimiento, carga, 2 s de ejecución, barrido de
toques, cuatro toques largos y 10 s adicionales. Invaders se midió
también en 7×5. Los resultados son observaciones reproducibles del
ensayo, no máximos garantizados de todas las interacciones.

Límites definidos en [tacmag_app_package.h](../../firmware/rp2354-master/tacmag_app_package.h),
[tacmag_files.h](../../firmware/rp2354-master/tacmag_files.h) y
[tacmag_lua.h](../../firmware/rp2354-master/tacmag_lua.h).
La reserva de flash es explícita en
[CMakeLists.txt](../../firmware/rp2354-master/pico/CMakeLists.txt).
