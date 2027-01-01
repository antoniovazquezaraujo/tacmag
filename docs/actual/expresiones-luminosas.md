# Lenguaje de luz: expresiones y widgets de TacMag

**Propuesta experimental**, 1 de enero de 2027. Un píxel dispone de un LED
RGB y una superficie táctil; no tiene texto ni iconos. Del mismo modo que una
GUI usa iconos, barras de progreso, diálogos y botones, TacMag puede tener
componentes de luz expresivos y reutilizables.

Los nombres de este catálogo son indicaciones para diseñar una aplicación,
no una afirmación de que la emoción sea universalmente reconocible. El
[Laboratorio de un píxel](../../simulator/un-pixel/index.html) permite
probarlos: abrir la aplicación blanca **Expresiones**, hacer clic para pasar
a la siguiente señal y doble clic para repetirla. Ningún efecto del catálogo
modifica el formato del menú ni intercepta la pulsación larga de alimentación.

## Catálogo

El identificador ASCII es estable dentro del prototipo y no pretende
ser aún un símbolo de la API Lua. Los valores temporales son nominales
del simulador; los colores son RGB, no mediciones de luz física.

| Identificador | Nombre | Aspecto y duración del ciclo | Qué puede expresar |
| --- | --- | --- | --- |
| `temblor` | **Inquietud** | Rojo con tres crestas de intensidad desiguales (1,3 s), sin apagarse del todo. | Nerviosismo, impaciencia, espera inquieta. |
| `respiracion` | **Esperanza** | Azul que aumenta y disminuye suavemente (3,6 s). | Calma expectante, posibilidad, acompañamiento. |
| `explosion` | **Alegría** | Estallido verde en 110 ms, que se apaga gradualmente; ciclo de 2,3 s. | Celebración, alcanzar una meta. |
| `parpadeo` | **Llamada** | Azul: 330 ms encendido cada segundo. | Aviso ordinario, petición de atención no urgente. |
| `duda` | **Duda** | Vacilación suave ámbar, violeta y turquesa; ciclo de 2,82 s. | Indecisión, estado ambiguo. |
| `tension` | **Mal humor** | Transición roja a amarilla y de vuelta, en 4 s. | Tensión persistente, frustración. |
| `estallido` | **Sorpresa** | Negro a azul en 1,8 s, estallido rojo breve y apagado; 3,8 s. | Giro inesperado, acontecimiento repentino. |
| `pregunta` | **Pregunta** | Ámbar tenue 180 ms, pausa 220 ms y ámbar brillante 430 ms; espera larga, 2 s en total. | Decisión pendiente de la persona. |
| `ocupado` | **Pensando** | Violeta que crece despacio (1,5 s), cae y reposa; 2,3 s. | Trabajo de duración desconocida. |
| `aceptado` | **Aceptado** | Un destello blanco de 130 ms. | Confirmación inequívoca de una operación. |
| `rechazo` | **Rechazado** | Dos destellos rojos de 130 ms separados por 220 ms. | No se ha aceptado una operación. |
| `alarma` | **Alarma** | Rojo periódico a 2,5 Hz (180 ms encendido / 220 ms apagado). | Aviso urgente que pide atención. |
| `progreso` | **Progreso** | Cian en seis escalones de brillo; ciclo de 3,6 s en el laboratorio. | Avance conocido o demostrativo. |
| `listo` | **Listo** | Verde fijo. | Preparado para recibir una acción. |

El laboratorio repite Aceptado y Rechazado con una pausa larga únicamente
para observarlos. Una app real muestra esa confirmación una sola vez, después
recupera su estado anterior. Progreso repite una rampa ilustrativa; un widget
real establecerá el brillo según un progreso medido por la aplicación y no
simulará un porcentaje que no conoce. Listo es un estado fijo, no una animación.

## Qué sería un widget

Una expresión solo describe **cómo** se ilumina el píxel. Un widget también
gestiona **cuándo** y **por qué** aparece una señal, sus transiciones, el gesto
admitido y el resultado. Propuesta de componentes:

| Widget | Significado y ciclo de vida | Interacción |
| --- | --- | --- |
| Indicador de estado | Listo al estar disponible; Pensando durante una operación. | No consume toques salvo que la app decida hacerlo. |
| Notificación | Llamada para un aviso no crítico. | Reconocer con clic si así lo define la app. |
| Confirmación | Pregunta mientras espera; Aceptado o Rechazado al resolver. | Clic alterna las opciones sí/no; doble clic confirma la que se indica. No se resuelve por espera. |
| Resultado | Aceptado, Rechazado, Alegría o Sorpresa al finalizar. | Reproduce una vez y retorna al estado anterior. |
| Alarma | Alarma repetida mientras existe un aviso que debe reconocer el usuario. | Clic reconoce; el widget no presupone que se haya resuelto la causa. |
| Contador | Grupo de destellos con pausa; cero = pulso largo. | Clic incrementa/recorre; doble confirma. |
| Progreso | Intensidad cian proporcional a una magnitud conocida; Pensando si es indeterminada. | Actualización por la app, no por el reconocimiento de gestos. |

Conviene que el futuro sistema centralice el registro de expresiones y sus
parámetros (nombre, tipo, duración, reproducción, color y brillo); que el
código de una aplicación pueda pedir una expresión por ID sin reconstruir
una secuencia a mano. Los widgets se compondrían sobre esa capa con
temporización no bloqueante.

Idea de API futura (seudocódigo, **todavía no forma parte de TacMag Lua**):

```lua
-- Mostrar una confirmación visual sin reconstruir el patrón.
pixel:expression("aceptado", { mode = "once" })

-- Indicar un trabajo en curso o progreso conocido, sin bloquear el runtime.
status:set("ocupado")
progress:set(0.65)
confirm:ask(function (accepted)
    if accepted then status:set("aceptado")
    else status:set("rechazo") end
end)
```

La gestión del píxel debe decidir qué señal tiene prioridad si coinciden
compromisos: alimentación prevalece sobre la aplicación; una alerta activa
prevalece sobre una expresión decorativa; un resultado transitorio devuelve
el control al estado anterior. Un widget no debe bloquear el reloj, interceptar
la alimentación ni consumir todos los clics sin definir su salida.

## Validación y límites

- Comprobar si cada señal se reconoce sin leer la documentación, y si la
  persona distingue Inquietud/Mal humor y Pregunta/Rechazado por ritmo,
  no solo por color.
- Evaluar las expresiones con diferentes configuraciones ópticas, brillo
  ambiente y daltonismo. Mantener el número de efectos reconocibles bajo
  revisión; un catálogo enorme no equivale a mejor interfaz.
- Los destellos repetidos del prototipo no superan 3 Hz. No usar estos
  componentes como alarmas de seguridad certificadas ni aplicar sin
  probar brillo y área de la malla.
- El laboratorio es una implementación JavaScript de referencia. Los
  widgets y la API Lua son propuestas; no se ha cambiado el firmware ni
  definido el almacenamiento de expresiones como paquetes independientes.
