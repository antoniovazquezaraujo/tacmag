# Propuesta: un píxel, un botón

Prototipo de UX para el maestro autónomo de TacMag, solicitado el 1 de enero
de 2027. **No es firmware ni un catálogo Lua integrado todavía.** Su objetivo
es probar una gramática de interacción antes de convertirla en API.
El [laboratorio](../../simulator/un-pixel/index.html) se abre en el navegador
sin servidor; el único control de la pieza virtual es el píxel.

## Selector

- Encendido: menú que identifica por **color fijo** la app seleccionada, empezando por la última realmente ejecutada.
- Clic: siguiente app (cíclico). Doble clic: confirmar y ejecutar.
- No se ejecuta por esperar. Los clics no confirmados no cambian la preferencia.
- La pulsación larga **solo** enciende/apaga; no llega a la app. Para volver
  al selector: apagar y encender. No restablece el catálogo; finaliza la app
  actual y reinicia su estado volátil al seleccionarla de nuevo.
- La batería/suministro real y su encendido siguen siendo un problema
  eléctrico independiente. Este laboratorio simula solo el control de potencia,
  no afirma que el maestro ya pueda despertarse sin alimentación.
- El catálogo inicial tiene seis apps JS experimentales. El simulador
  recuerda el identificador de la última seleccionada con éxito mediante
  almacenamiento local cuando está disponible. Si no está instalado o no
  se puede leer, selecciona la primera. No hay ejecución automática.
- En una integración futura, lista/activa los programas del catálogo existente
  (pasarela USB y flash); el color del menú es un metadato de presentación, no el
  identificador persistente del paquete. Para más de seis apps, evaluar
  un límite de favoritos o mecanismos adicionales antes de ampliar códigos.

## Dos gestos más alimentación

En el laboratorio el clic dura al menos 35 ms (filtro preliminar), el doble
exige un segundo inicio de toque antes de 280 ms desde el primero y la
pulsación larga dura 1500 ms. Valores **de prueba**, por medir con el electrodo
y no equivalentes al evento Lua `on_long_touch` de 600 ms de la malla.

Hay un único reconocedor y una sola emisión por gesto. Esperar la ventana
de doble clic antes de entregar el clic evita encender una app, alterarla o
avanzar otro elemento inadvertidamente. Si el segundo toque se convierte en
pulsación larga, se descarta el clic pendiente. Se ignoran repeticiones de
tecla y otros dedos; cancelar un toque no genera acción. Al confirmar una
gestión de tiempo se conserva el instante y el estado de la aplicación al
inicio del primer toque. Por ejemplo, si el temporizador acaba durante
la espera del doble clic, un toque iniciado antes de terminar añade un
minuto al plazo anterior, no silencia la alarma. Si el cronómetro alcanza
su máximo durante la espera, el clic iniciado mientras contaba lo pausa
en el instante de tocar. El reloj sigue avanzando durante la clasificación;
una cancelación o pulsación larga descarta el contexto sin ejecutar clic.
El juego de reflejos y el tap tempo también conservan el instante original.

## Casos de prueba de uso

### Selector y apps

| App / color fijo en el menú | Clic | Doble clic | Información del píxel |
| --- | --- | --- | --- |
| Temporizador · naranja | En edición suma 1 min (ciclo 1–9); en marcha añade 1 min si cabe; alarma silencia | En edición inicia; en marcha cancela; alarma silencia | Cuenta los minutos durante edición, pulso lento en marcha, alarma roja rápida |
| Lámpara · fucsia | Enciende/apaga | Cambia color y enciende | Luz fija u oscura |
| Cronómetro · azul intenso | Arranca/pausa/reanuda | Pone a cero y pausa | Pulso de 1 Hz al contar; en pausa muestra minutos en azul claro, decenas de segundos violetas y unidades blancas, con cero largo; 9:59 máximo |
| Metrónomo · turquesa | Marca el tempo con dos o más clics separados | Arranca/para | Destello violeta por beat, sin audio. 40–180 ppm |
| Reflejos · lima | Reacciona a verde, o error si se adelanta | Inicia/repite ronda en reposo/resultados | Oscuro durante espera aleatoria; verde = ¡ya!; 1–5 destellos según tiempo de reacción, rojo si se adelanta o agota |
| Expresiones · blanco | Recorre catorce expresiones | Reinicia la expresión elegida | Catálogo de sensaciones y señales de interfaz (ver abajo) |

El clic no equivale siempre a aceptar ni el doble siempre a negar. La
semántica depende del estado de la app; la convención en **menús** es
clic = recorrer/cambiar, doble = confirmar. Si una app pregunta sí/no,
puede recorrer las dos opciones mediante clic y confirmar mediante doble,
sin imponer un significado contradictorio a los mismos dos gestos.

### Gramática luminosa experimental

- Destello blanco breve = aceptado; doble destello rojo = rechazo.
- Repetición lenta = esperando / funcionando, según la app.
- Rápido rojo (2,5 Hz) = alarma o error; un toque la silencia en el
  temporizador. No usar strobes por encima de 3 Hz.
- Cuenta de pulsos = cantidad; un pulso largo representa cero.
- El menú usa seis colores fijos claramente diferenciados; las señales de
  ejecución usan otra paleta. Esto simplifica la selección, pero depende
  del color: habrá que estudiar accesibilidad para daltonismo tras la prueba.
  El cronómetro indica cada grupo por orden fijo, con pausa.
- Las señales no sustituyen un dispositivo de seguridad, alarma clínica
  ni temporizador de precisión validado.

## Laboratorio de expresiones

El [catálogo de expresiones y widgets luminosos](expresiones-luminosas.md)
documenta los catorce estados presentes en la aplicación Expresiones, sus
nombres, tiempos, intención y posible uso como componentes reutilizables.
Clic recorre, doble clic reinicia; mantener pulsado sigue reservado a
alimentación. En el laboratorio se repiten incluso confirmaciones puntuales
para poder estudiarlas; en una aplicación real serían transitorias.

## Validación pendiente antes de firmware

Probar sin ayuda visible en una maqueta física: distinguir los seis colores fijos del selector con la óptica elegida, elegir la app correcta, confirmar
sin giros accidentales, apagar y volver a seleccionar; captar cantidades
(con 6–9 pulsos la espera es mayor), falsos dobles clics y metrónomo rápido.
Medir tiempos de contacto/rebote, gesto de apagado y batería autónoma
cuando esté disponible. La UX debe funcionar con luz ambiente; la accesibilidad de un menú
de color fijo queda explícitamente pendiente de validar. La velocidad de destellos es
conservadora, no certificación médica.

El firmware posterior tendría que reconocer los gestos en la capa del
maestro antes de Lua, reservar la alimentación en hardware/sistema,
exponer eventos de clic/doble clic junto a los eventos de contacto que ya
existen y persistir solo la última app activada en el catálogo, con
recuperación segura. No modificar por ahora el comportamiento de las
aplicaciones de malla ni los identificadores del protocolo.
