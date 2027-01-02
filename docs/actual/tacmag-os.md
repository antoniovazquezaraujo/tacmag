# TacMag OS: laboratorio de interacción del dispositivo

Esta fase se dedica a la experiencia completa antes de decidir el hardware.
Separa el sistema que selecciona e instala aplicaciones del código de cada
aplicación. El [dispositivo virtual](../../simulator/studio/device.html)
usa el mismo motor C/Lua WebAssembly que Studio. El menú y el almacenamiento
son un prototipo JavaScript, deliberadamente **no** firmware de producción.

## Encendido, menú y vuelta

- Mantener la pieza maestra 1,3 segundos enciende y apaga el dispositivo.
- En una sola pieza (o una malla sin columna central disponible): un
  clic recorre las aplicaciones, dos clics abren la seleccionada y tres
  vuelven desde ella. El color fijo identifica la app en el menú.
- En mallas de tres columnas o más con piezas en la zona central:
  lateral izquierdo = anterior; derecho = siguiente; centro = ejecutar.
  Ambos extremos, pulsados dentro de 150 ms y mantenidos 400 ms, vuelven al
  menú desde cualquier app. El color central corresponde a la app, las
  barras en degradado gris discreto son guías del menú y desaparecen al ejecutar. Con ratón,
  Mayús + mantener pulsado un extremo simula el segundo dedo (solo en el
  laboratorio de PC).
- En geometrías donde falta el centro, el maestro conserva los gestos
  de un píxel. En la primera versión se exige una componente conectada.

### Identidad visual según el tamaño

El color de cada aplicación permanece fijo en un píxel. En una malla
pequeña con laterales, el centro presenta un pictograma de 3 × 3 adaptado
a las celdas que caben (cuando el espacio es mínimo conserva al menos
una celda del color propio). A partir de 7 × 5 y con toda la zona central
disponible, el nombre se desplaza a una columna cada 180 ms mediante la
fuente de 3 × 5 compartida con Letras. Los nombres cortos que caben se
centran sin desplazarse. Los laterales mantienen un degradado gris fijo de arriba a abajo;
sus gestos siguen disponibles. Al cambiar de app, el texto empieza de
nuevo por su primera letra. En las mallas irregulares se usa el símbolo
si no hay una zona central completa.

El sistema consume los gestos reservados; no envía tres clics a Lua al
volver ni las dos pulsaciones que constituyen el gesto lateral completo.
Un acorde abortado durante una app sí se entrega a la aplicación. La
ventana de 260 ms distingue clic, doble y triple. Los clics no reservados
de un píxel llegan a Lua con los intervalos relativos de la secuencia
reproducidos; hay latencia adicional y no se conserva el timestamp
absoluto. En malla, los toques centrales sin reserva son inmediatos;
los laterales pueden esperar hasta 150 ms. El maestro reserva la
pulsación larga, de modo que sus otras pulsaciones se entregan al soltar.
Los arrastres normales conservan el solapamiento de pulsaciones entre
celdas, como exige el mezclador. Estas temporizaciones son parámetros
experimentales, no una API de tiempo real definitiva. Hay que medir la
jugabilidad, especialmente para un juego de reflejos, teclas simultáneas
y combinaciones de dos jugadores.

## Catálogo e instalación

Cada app se guarda como paquete binario v1 exacto, con su SHA-256, versión
y color de menú. Se comprueba la integridad al cargar el catálogo, al
instalar y antes de ejecutar. El dispositivo recrea el paquete con el
motor real y comprueba la igualdad de los bytes antes de continuar la
simulación. Las aplicaciones del catálogo se conservan al cerrar el
navegador, igual que la disposición virtual elegida; la instalación no ejecuta ni activa automáticamente. Al arrancar
se muestra la última app seleccionada, no se arranca sin confirmación.

Desde Studio, ejecutar el Lua y pulsar «Instalar en dispositivo virtual».
También es posible instalar ejemplos preexistentes desde el panel externo
de laboratorio, actualizar un ID con confirmación y eliminar aplicaciones.
Los ejemplos con un tamaño mínimo conocido aparecen solo en mallas
compatibles; el resto puede probarse directamente con su propia lógica.
El modo de pantalla completa muestra únicamente los píxeles. Atrás
del móvil o Escape vuelve al panel externo sin reiniciar la aplicación.

## Experimento con el almacenamiento

La organización del producto sigue siendo 280 KiB reservados, 4 ranuras
de 68 KiB (3 instaladas + una de actualización) y dos sectores de
directorios de 4 KiB. En el laboratorio se ensaya una alternativa:

- 204 KiB asignables a paquetes, en sectores de 4 KiB.
- 68 KiB reservados para preparar la actualización.
- 8 KiB para directorios redundantes.
- El tamaño asignado de cada app se redondea al sector completo.
- No se modifica la versión anterior hasta que la nueva pasa la validación
  y cabe en el presupuesto. El almacenamiento del navegador es un único
  registro y un fallo de escritura no cambia el catálogo en memoria.
- No se conecta a USB y no se afirma equivalencia entre localStorage y
  las garantías de borrado/escritura física. El diseño de directorios,
  asignador, recuperación transaccional y compactación real queda para
  una siguiente revisión con sus pruebas de cortes.

Este modelo admite ocho paquetes pequeños en la prueba automatizada y
los 17 ejemplos medidos anteriormente cabrían por bytes/sectores. Al
ser una simulación debe confirmar la ergonomía del selector y de la
instalación antes de programar la flash del aparato.

## Siguiente decisión

Después de probar el modo dispositivo con una sola pieza y una malla
grande, revisar los umbrales de gesto y el lenguaje visual. Diseñar
el catálogo real y el servicio de instalación con sectores variables
y migración de formato por separado, sin alterar la protección eléctrica
ni afirmar aún la equivalencia física. Revisar la interfaz de la app
antes de trasladarla al firmware.
