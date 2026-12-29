# Comunicación eléctrica entre píxeles

La comunicación de TacMag no debería depender de radio entre píxeles. La
opción más sencilla y robusta para el primer prototipo es usar **contactos
eléctricos dedicados en cada lado**: energía por unos contactos y datos por
otros. Cada píxel habla solo con sus vecinos físicos y los mensajes avanzan
de salto en salto por la malla.

## Contactos por lado

Una propuesta simétrica para cada borde:

```text
+  D  GND  D  +
```

- `+`: alimentación, duplicado para repartir corriente y dar redundancia.
- `GND`: masa común.
- `D`: datos, duplicado para redundancia al flexionar o como par
  diferencial.
- Dos imanes pequeños para unión mecánica, separados de los contactos
  eléctricos.

La simetría hace que, gire como gire el píxel, positivo se enfrente a
positivo, masa a masa y datos a datos. Esto evita polaridades invertidas al
montar piezas sin mirar la orientación.

## Enlace de datos recomendado para v0

Para el prototipo inicial: **serie semidúplex por cada borde**, parecido a
un UART de un solo hilo.

- Nivel lógico de 3,3 V con salida open-drain y resistencias pull-up.
- Reposo en alto; quien transmite baja la línea para enviar bits.
- Velocidad inicial prudente: 115200 bit/s, con margen para subir si los
  contactos se comportan bien.
- Tramas pequeñas con preámbulo, longitud, tipo, origen, destino, secuencia,
  TTL, payload y CRC.
- Confirmación `ack` y reintentos cuando un contacto falla un instante.
- Escucha antes de transmitir y espera aleatoria breve si ambos vecinos
  quieren hablar a la vez.
- Deduplicación por origen y secuencia para que un mensaje reenviado no
  circule eternamente.

Los dos contactos `D` pueden unirse internamente como el mismo bus para
redundancia, o usarse como par diferencial si el ruido del LED y de la
alimentación lo exige. El par diferencial es más robusto, pero añade
transceptores y complejidad; para el primer prototipo conviene probar antes
el bus simple.

## Energía y datos separados

Separar energía y datos simplifica mucho:

- La alimentación puede ser una barra común, por ejemplo 5 V para LED y
  corriente entre piezas, con regulador local de 3,3 V para el
  microcontrolador.
- Cada borde debería tener limitación de corriente o eFuse para que un
  cortocircuito al montar no tumbe toda la malla.
- Protección ESD y resistencias serie en datos, porque los contactos quedan
  expuestos y se tocan con los dedos.
- Condensadores locales y arranque suave para evitar caídas de tensión al
  conectar una pieza en caliente.
- Detección de vecino por actividad en datos, latidos periódicos y, si hace
  falta, una pequeña tensión de sensado en el contacto.

## Cómo viaja un mensaje por la red

Un píxel no transmite “a la red” de una vez. Transmite a un vecino por un
borde concreto. Ese vecino decide si el mensaje es para él, si debe
reenviarlo a otros vecinos o si ya lo había visto.

Ejemplo: una onda táctil.

1. El píxel tocado envía `onda` a sus vecinos.
2. Cada vecino se enciende, marca el identificador como visto y reenvía a
   sus otros vecinos.
3. El TTL y la deduplicación evitan bucles infinitos.

Ejemplo: estado de tres en raya.

1. El píxel tocado actualiza el tablero y sube la versión.
2. Envía el estado a sus vecinos.
3. Cada vecino acepta solo si la versión es más nueva y reenvía la novedad.

## Alternativas consideradas

### Datos sobre la alimentación

Modular la línea de energía ahorra contactos, pero mezcla datos con ruido de
PWM del LED, cambios de corriente y caídas de tensión. Es posible, pero más
difícil de depurar en un primer prototipo.

### Acoplamiento capacitivo o inductivo

Permitiría piezas selladas sin contactos expuestos y buena flexión, pero
exige alineación, electrónica analógica y más consumo. Interesante para una
versión posterior, no para validar la idea.

### Radio entre píxeles

Bluetooth o similar eliminaría contactos de datos, pero encarece cada
esclavo, consume más, complica saber quién es vecino físico de quién y hace
la topología menos tangible. La radio encaja en el maestro para hablar con
el móvil, no entre cada píxel.

## Flexión y contactos

Para que la malla pueda doblarse sin perder contacto:

- bordes redondeados o biselados que actúen como bisagra magnética;
- contactos tipo pogo pin o láminas elásticas cerca del eje de giro;
- pistas conductoras en arco para mantener contacto durante la flexión;
- duplicación de alimentación y datos para que un contacto momentáneamente
  abierto no apague la pieza;
- protocolo tolerante a microcortes: CRC, reintentos y latidos.

## Qué debe validar el prototipo

- Corriente máxima por contacto sin calentar ni caer tensión.
- Fiabilidad de datos al unir, separar, girar y flexionar.
- Falsos toques o resets al conectar en caliente.
- Ruido del LED sobre la línea de datos.
- Tiempo de descubrimiento de vecino y de propagación por varios saltos.
- Comportamiento si un contacto se ensucia, se oxida o queda medio apoyado.
