# Hardware y contactos

## Tipos de píxel propuestos

### Píxel esclavo

- Fino y lo más barato posible.
- LED RGB.
- Detección táctil capacitiva.
- Microcontrolador pequeño o electrónica equivalente.
- Conectores magnéticos en los lados.
- Sin batería ni radio propia, en principio.

### Píxel maestro portátil

- Algo más grueso que el esclavo.
- Batería.
- Puerto de carga.
- Wi-Fi y/o Bluetooth.
- Alimenta y coordina una parte de la malla.

En una estructura grande podrían repartirse varios maestros para distribuir energía y reducir la dependencia de un único punto.

### Píxel de alimentación por cable

Alternativa para uso no portátil: un píxel fino con conector USB —inicialmente se mencionó mini USB— conectado a un alimentador. La energía se repartiría al resto de la malla por los contactos laterales.

## Contactos por arista

Propuesta inicial: cinco contactos físicos, con tres funciones eléctricas, dispuestos simétricamente:

```text
positivo — datos — masa — datos — positivo
```

La simetría hace que, al enfrentar dos aristas, positivo caiga sobre positivo, masa sobre masa y datos sobre datos aunque el píxel esté girado. Duplicar positivo ayuda a repartir corriente y duplicar datos aporta redundancia si un contacto pierde presión al doblar la malla. El contacto central de masa podría ser más ancho.

Aparte de los contactos eléctricos, cada arista llevaría pequeños imanes para la unión mecánica.

Una alternativa de solo dos contactos enviaría los datos modulados sobre la alimentación, pero complicaría la electrónica y la identificación de vecinos por arista.

## Flexión y plegado

Interesa que los contactos permitan que la malla sea flexible o plegable sin desconectarse.

Una posible solución es diseñar cada borde como una pequeña bisagra magnética:

- Cantos biselados o redondeados.
- Imanes que mantienen unidas las piezas permitiendo cierto giro.
- Contactos elásticos, como pines con muelle, cerca del eje de giro.
- Pistas conductoras en arco para que el contacto se deslice sin interrumpirse.

Esto permitiría superficies curvas, esquinas, cilindros o estructuras tridimensionales. Quedan por estudiar el ángulo máximo, el desgaste, la presión necesaria y el riesgo de cortocircuitos durante el movimiento.
