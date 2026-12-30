> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Software de cada píxel: maestro, esclavo y USB

La diferencia importante no es que el maestro sea «el cerebro» y los
esclavos sean LED tontos. En TacMag, **todos los píxeles ejecutan software**:
detectan toques, hablan con vecinos, aprenden su posición, ejecutan la
aplicación y deciden su luz localmente.

El maestro añade energía, conectividad y servicios. El esclavo es más barato
y fino porque no lleva batería ni radio, pero sigue siendo un nodo completo.

## Resumen por tipo

| Capacidad | Esclavo | Maestro | USB |
| --- | --- | --- | --- |
| LED RGB y sensor táctil | Sí | Sí | Sí |
| Microcontrolador y runtime de aplicaciones | Sí | Sí | Sí |
| Comunicación con vecinos por contactos | Sí | Sí | Sí |
| Alimenta a la malla | No | Sí, batería | Sí, adaptador |
| Batería y carga | No | Sí | No necesariamente |
| Wi-Fi/Bluetooth | No | Sí | Opcional |
| Instala aplicaciones desde móvil/internet | No | Sí | Sí, por cable o radio opcional |
| Reloj y sincronización de la malla | Recibe | Emite | Emite |
| Funciona solo | No, sin energía | Sí | Sí, enchufado |
| Grosor y coste | Menor | Mayor | Menor |

## Capas de software en cada píxel

```text
Aplicación del usuario
        │
API TacMag: toque, luz, forma, vecinos, estado, mensajes
        │
Runtime: sandbox/bytecode, límites de CPU/memoria/brillo
        │
Red de malla: gossip, estado compartido, rutas, deduplicación
        │
Protocolo de vecino: hola, latido, coordenadas, ACK, reintentos
        │
Drivers: LED/PWM, tacto capacitivo, contactos laterales, energía
        │
Microcontrolador y hardware
```

En el maestro se añaden servicios laterales: Wi-Fi/Bluetooth, gestión de
batería, catálogo e instalación de aplicaciones, actualizaciones de firmware,
hora de red y puerta de enlace hacia el móvil o internet.

## Arranque de un esclavo

1. Recibe energía por los contactos laterales.
2. Comprueba tensión y temperatura; si la alimentación es insuficiente, no
   enciende el LED a plena potencia.
3. Inicializa LED, sensor táctil y enlaces con los cuatro lados.
4. Envía un mensaje `hola` a cada vecino con su identificador, tipo,
   capacidades y versión de firmware.
5. Escucha respuestas y construye su tabla de vecinos.
6. Aprende coordenadas relativas: el origen suele ser un maestro o USB, y
   cada píxel deriva su posición sumando el desplazamiento desde un vecino.
7. Pide el manifiesto de la aplicación activa: id, versión, tamaño y hash.
8. Recibe la aplicación por trozos desde vecinos, verifica el hash y la
   ejecuta en el runtime.
9. Empieza a responder a toques, renderizar su luz y propagar estado.

Si no hay maestro ni USB en su componente, el esclavo no tiene energía y no
arranca. No es un estado de reposo: está apagado.

## Arranque de un maestro

1. Comprueba batería, carga, temperatura y límites de corriente.
2. Alimenta los contactos laterales con protección contra cortocircuitos.
3. Arranca igual que un esclavo como nodo de la malla.
4. Levanta Wi-Fi/Bluetooth y servicios de configuración.
5. Ofrece la aplicación seleccionada a la malla: manifiesto, trozos y
   versión.
6. Emite balizas de tiempo para sincronizar animaciones.
7. Actúa como puerta de enlace: avisos al móvil, hora, clima, mensajes o
   cualquier dato externo que una aplicación autorizada necesite.
8. Vigila consumo total y puede bajar brillo si la batería o los contactos
   no dan para más.

Un maestro solo, sin esclavos, sigue siendo útil: es la IntelliLamp.

## Arranque de un píxel USB

El USB se parece a un esclavo fino con fuente de energía. Puede limitarse a
alimentar e introducir aplicaciones por cable, o incluir radio si conviene.
Su ventaja es coste y grosor; su límite es que necesita adaptador.

## Protocolo entre vecinos

Cada lado físico necesita detectar conexión y transportar datos. Una trama
mínima podría contener:

```text
magic | versión | tipo | origen | destino | secuencia | TTL | payload | CRC
```

Tipos de mensaje iniciales:

- `hola`: identidad, tipo, capacidades y firmware.
- `latido`: sigo aquí, energía, temperatura, versión de aplicación.
- `coordenadas`: origen, época y posición del emisor.
- `manifiesto`: aplicación activa, versión, tamaño y hash.
- `trozo-app`: fragmento de aplicación.
- `estado`: clave compartida, valor, contador y nodo autor.
- `mensaje`: evento de aplicación, por ejemplo una onda.
- `ack`: confirmación y control de reintentos.
- `energia`: presupuesto, límites y avisos de baja batería.

El enlace debe tolerar contactos imperfectos: CRC, reintentos, deduplicación
por secuencia, mensajes pequeños y reenvío solo de novedades.

## Coordenadas y forma

La malla no tiene una pantalla central que sepa dónde está cada pieza. Cada
píxel aprende:

- quiénes son sus vecinos;
- su coordenada relativa;
- qué otros nodos existen por gossip;
- los límites y la forma aproximada del conjunto.

Cuando la malla se separa, cada componente alimentada puede elegir un nuevo
origen y seguir funcionando. Cuando dos componentes se unen, una época o
versión de coordenadas evita mezclar mapas incompatibles.

## Aplicaciones y estado

La aplicación se replica en todos los píxeles alimentados. Cada uno ejecuta
la misma lógica, pero con su posición, vecinos y toques locales.

El estado compartido se versiona. Ejemplo: en tres en raya, el tablero no
vive en el maestro; vive replicado en los nueve píxeles. Tocar una casilla
actualiza el estado y el cambio se propaga de vecino en vecino.

Si la malla se parte en dos, cada parte puede seguir con su copia. Al
reunirse, el framework resuelve conflictos por versión y, si la aplicación lo
necesita, con reglas propias.

## Varios maestros

Puede haber varios maestros para alimentar una malla grande. A nivel software
deben coordinarse:

- uno actúa como puerta de enlace principal;
- los demás alimentan y repiten mensajes;
- si el principal desaparece, otro puede tomar el relevo;
- si dos maestros traen aplicaciones distintas, gana la versión o selección
  más reciente según una regla visible para el usuario;
- el presupuesto de energía se reparte para no sobrecargar contactos.

## Seguridad y límites

- Aplicaciones en sandbox o bytecode con límites de CPU y memoria.
- Permisos para Wi-Fi, avisos externos y sensores especiales.
- Firmas o hashes para aplicaciones y firmware.
- Watchdog: si una aplicación se cuelga, el píxel vuelve a un estado seguro.
- Límites de brillo, corriente y temperatura por píxel y por contacto.
- Actualizaciones recuperables: una actualización fallida no debe dejar la
  pieza muerta.

## Qué cambia en el simulador actual

El simulador ya modela la parte esencial: nodos independientes, mensajes
entre vecinos, coordenadas aprendidas, gossip, aplicaciones replicadas y
apagado sin energía. Todavía no modela tramas reales, errores de contacto,
consumo, batería, Wi-Fi ni instalación de aplicaciones por trozos.

## Qué papel juega el maestro dentro de una aplicación

Dentro de la aplicación, el maestro ejecuta el mismo programa que los demás
píxeles. No es un jefe que decide por todos. Es un píxel más, con
capacidades extra: energía, radio, batería, reloj y puerta de enlace.

Cada píxel decide qué hacer a partir de:

- su propio toque;
- su posición y la forma aprendida;
- sus vecinos y cambios de vecindad;
- mensajes que recibe;
- estado compartido, si la aplicación lo usa;
- tiempo local o fase sincronizada;
- sus capacidades, por ejemplo ser maestro o tener batería.

El maestro importa en una aplicación cuando esta necesita algo externo o
global: instalar o cambiar de aplicación, recibir datos de internet, avisar
al móvil, guardar una copia, sincronizar la hora o limitar el brillo por
batería. Si la aplicación no necesita nada de eso, el maestro se comporta
como cualquier otro píxel.

Algunas aplicaciones pueden elegir un **coordinador** temporal para una
tarea global, como guardar una partida o repartir turnos. Ese coordinador no
tiene por qué ser el maestro físico; puede ser cualquier píxel alimentado, y
si desaparece, otro puede asumir el papel.

## Ejemplo: lienzo para dibujar

En un lienzo, cada píxel guarda principalmente su propio color. Tocar un
píxel lo pinta; arrastrar el dedo pinta una secuencia de píxeles. No hace
falta que cada uno guarde todo el dibujo.

Si el lienzo se separa en dos partes alimentadas, cada parte conserva su
fragmento del dibujo y puede seguir pintándose. Al volver a unirlas, el
dibujo completo reaparece porque cada píxel conservó su color. El maestro
solo intervendría si se quiere guardar el dibujo en el móvil, compartirlo o
restaurarlo después.

## Separar la malla: cada aplicación decide

Que el estado pueda replicarse no significa que toda aplicación deba seguir
funcionando partida en dos. La aplicación declara su política:

- **Seguir por separado:** lienzo, luz, señalización, onda táctil.
- **Pausar:** tres en raya si deja de haber un 3×3 válido.
- **Terminar o reiniciar:** juegos o procesos que pierden sentido sin la
  forma completa.
- **Degradar:** letras que pasan a una fuente menor o a un solo símbolo.

La plataforma ofrece energía, mensajes, forma y estado; la aplicación decide
qué significa perder o ganar píxeles.

## ¿Debe enterarse un píxel de cambios lejanos?

Solo de los que afectan a su comportamiento. Hay tres niveles de
conocimiento:

1. **Vecinos inmediatos:** conexión y desconexión física en sus cuatro
   lados. Esto lo detecta el propio píxel al instante.
2. **Resumen de forma:** número de píxeles, límites, si la forma sigue
   siendo rectangular, si hay maestro/USB y si la aplicación sigue siendo
   válida. Esto se propaga por gossip cuando cambia.
3. **Topología completa:** mapa de todos los píxeles. Solo la necesitan
   aplicaciones especiales o herramientas de diagnóstico; mantenerla en
   todos sería caro e innecesario.

Si se retira un píxel cinco posiciones más arriba, primero se enteran sus
vecinos: dejan de recibir su latido o pierden contacto. Después propagan una
novedad de forma. Un píxel lejano recibe el resumen tras varios saltos, pero
solo reacciona si le importa.

Ejemplos:

- En un lienzo, retirar un píxel lejano no cambia el color de este píxel.
- En letras desplazándose, sí importa si cambia la anchura del panel.
- En tres en raya, importa si deja de existir un 3×3 válido.
- En una onda táctil, solo importan los vecinos por donde pasa la onda.
- Si la retirada parte la malla o deja una zona sin energía, esa zona se
  apaga o elige un nuevo origen según tenga alimentación.

Por tanto, la plataforma no debe inundar a todos con cada detalle. Debe
propagar cambios de forma y estado de forma agregada, con versiones y
posible espera breve para agrupar cambios seguidos cuando el usuario está
montando o desmontando piezas.
