> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Framework para aplicaciones

## Objetivo

Quien cree una aplicación no debería preocuparse por el protocolo entre aristas, el descubrimiento de vecinos, la sincronización o la distribución del programa. El framework debe ofrecer conceptos cercanos a la malla física:

- Píxeles.
- Vecinos y direcciones.
- Forma y posición.
- Sensores.
- Luz.
- Mensajes.
- Tiempo.
- Variables locales y compartidas.
- Capacidades especiales de los píxeles maestros.

Rust es una opción atractiva para el firmware y el runtime de cada píxel por su control de memoria y seguridad. El framework de aplicaciones podría tener una API en Rust y, encima, un lenguaje sencillo o bloques visuales que compilen al mismo modelo.

## Objetos principales

### `pixel` — el píxel actual

Representa el nodo que está ejecutando el código:

- Identificador físico.
- Tipo: esclavo, maestro o alimentado por USB.
- Posición relativa y orientación, si se conocen.
- Color y brillo actuales.
- Estado táctil.
- Batería y capacidades disponibles.

### `vecinos`

Permite referirse a los píxeles conectados directamente:

- Todos los vecinos.
- El vecino de una dirección concreta.
- Vecinos que sean maestros, bordes o tengan una capacidad determinada.
- Número de vecinos presentes.

### `malla`

Representa el conjunto descubierto:

- Número aproximado o exacto de píxeles.
- Anchura, altura y forma.
- Si la malla está dividida.
- Píxeles de borde e interiores.
- Grupos o etiquetas asignadas por el usuario.
- Estado compartido de la aplicación.

### Sensores

- Toque: inicio, fin, duración e intensidad si el hardware lo permite.
- Presencia de vecinos por cada arista.
- Ángulo de flexión entre píxeles, si se mide.
- Orientación o movimiento, si algún módulo lo incorpora.
- Nivel de batería y fuente de alimentación.
- Capacidades del maestro: Wi-Fi, Bluetooth, sonido, micrófono u otros sensores.

## Selectores

Una aplicación debería poder dirigirse a píxeles por su función o posición, no solo por su identificador físico:

```text
yo
mis vecinos
el vecino de la izquierda
todos los píxeles
los píxeles del borde
los píxeles con x par
el grupo "izquierda"
los maestros
los píxeles a distancia 2
```

Esto es importante porque un píxel concreto puede retirarse y sustituirse por otro. La aplicación debería seguir refiriéndose, por ejemplo, al píxel de la esquina o al grupo izquierdo, no a un número de serie.

## Acciones

- Encender, apagar, atenuar o cambiar de color.
- Parpadear o hacer una transición.
- Enviar un mensaje a un vecino, a un grupo o a toda la malla.
- Programar una acción después de un tiempo.
- Cambiar variables locales o compartidas.
- Solicitar una acción a un maestro: sonido, conexión, notificación, etc.

## Ejemplo de API conceptual

```rust
#[app]
fn intermitente(ctx: &mut Context) {
    ctx.on_touch(|pixel, mesh| {
        mesh.shared.activo = !mesh.shared.activo;
    });

    ctx.every(450.ms(), |pixel, mesh| {
        if mesh.shared.activo && pixel.parity() == mesh.shared.fase {
            pixel.light().on(Color::ORANGE);
        } else {
            pixel.light().off();
        }
    });
}
```

La sintaxis exacta está por decidir. El ejemplo solo muestra el nivel de abstracción buscado: la aplicación habla de toques, tiempo, paridad y luz; el framework se encarga de propagar el estado y mantener la topología.

## Responsabilidades ocultas del framework

- Descubrir vecinos y cambios de topología.
- Asignar coordenadas relativas y roles.
- Encaminar mensajes entre píxeles no adyacentes.
- Replicar el programa y las variables compartidas.
- Sincronizar relojes y fases de animación.
- Resolver qué ocurre al dividir o unir mallas.
- Limitar consumo de memoria, mensajes y energía por aplicación.
- Adaptar una aplicación a las capacidades reales de la malla.
- Ofrecer la misma API en el simulador y en el hardware.

## Preguntas abiertas

- ¿La API principal será Rust, un lenguaje propio sencillo o ambos?
- ¿Cómo se nombran y asignan grupos de píxeles tocándolos?
- ¿Qué parte del estado es local, compartida o persistente al apagar?
- ¿Puede una aplicación pedir sensores que solo tiene un maestro?
- ¿Cómo se versionan el framework y las aplicaciones?
