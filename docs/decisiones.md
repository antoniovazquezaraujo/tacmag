# Registro de decisiones

Cada decisión con fecha y motivo, para no reabrir lo cerrado ni perder
el porqué. Lo vigente resumido: [actual/especificacion.md](actual/especificacion.md).
Lo superado: [historia/](historia/).

## 2026-12-29

- **Nombre TacMag** (tactile + magnetic). IntelliLamp queda como
  nombre posible del modo de un píxel, no del proyecto.
- **Píxel de 2×2 cm**: cómodo para el dedo y cabe el microcontrolador.
- **Maestro ejecuta la app y el estado global; esclavos fijos** que
  reportan toques y reciben luz. Modo local solo para efectos que
  sobreviven a particiones.
- **Lua en el maestro**, generado normalmente por un LLM; esclavos
  sin Lua. Fuente legible conservado.
- **Radio, batería y sonido como módulos externos** desmontables que
  no ocupan celda; radio no integrada por defecto.
- **Batería**: varias a la vez; USB de carga; pulsación larga
  apaga/enciende el sistema; retirar/agotar una no apaga el resto.
- **Sin energía = apagado del todo.** Un píxel solo útil es maestro.
- **Chips**: esclavo CH32V203C8T6 (TouchKey, 4 USART, sin radio);
  maestro RP2354A (Lua/USB, tacto por software o TTP223). ESP32
  descartado como base por radio innecesaria y falta de TouchKey
  en el C3.
- **Primero rígido macho/hembra sin giro** (norte/oeste macho,
  este/sur hembra, orientación fija); bisagra 90° después.
- **Ajedrez aparcado**; juegos simples primero (tres en raya, Simon).
- Repositorio GitHub `antoniovazquezaraujo/tacmag`; Antonio pide que
  se le informe cuando haya avances.

## 2026-12-30

- **Probar todo por software antes de comprar.** Nada comprado.
  Antonio no quiere conectar tarjeta de pago; comprará él con enlaces.
- Repo **público**, `main` protegida; flujo `develop` + ramas cortas
  + PR con tests y revisión cruzada. Antonio aprueba fusiones con su
  palabra (las PR van bajo su usuario).
- Licencias: **Apache 2.0** software/docs, **CERN-OHL-P** hardware.
- Contactos **`+ GND D GND +`** (antes `+ D GND D +`): retorno
  duplicado, −29 % de caída; precio: un solo dato.
- Anti-phantom: aislamiento power-off + supervisor + guarda de raíl.
- **LED WS2812B-V6** (36 mA blanco) y **batería 2×1** como estándar
  de cálculo; 1×1 real insuficiente (~180 mAh).
- **MCU dormido**: reloj eco 16 MHz, RUN/ECO/DEEP; base ~2 mA.
- **Clip USB de borde** para paneles grandes/largos (propuesta de
  Antonio), varios repartidos desde regleta.
- **Extracción vertical** del píxel central (problema detectado por
  Antonio) y **huecos hembra** en vez de tiras (propuesta suya).
- **Dedo completo en la API**: `on_release` con duración y
  `on_long_touch` 600 ms; deslizar sin soltar. El toque largo exige
  confirmación del esclavo de 600 ms (retirar la pieza no borra).
- Tutorial visual con **Lua real** en la página (no gemelo JS) y
  **modo libre** (tamaño y plantilla/blanco/ejemplo a elegir).
- Simon como el juguete real: negro en reposo, cuadrante encendido
  solo mientras se pulsa.
- Imanes de **bloque escalonados en z**: los cilíndricos se solapaban
  en la esquina noroeste del mismo píxel (23,026 mm³).
- TTL del protocolo 16 → **128** saltos.
- Texto centrado (vertical siempre, horizontal si cabe).

## 2026-12-31

- **Grosor común 8,0 mm** para maestro y esclavos: la plancha debe
  apoyar plana, sin que el maestro sobresalga.
- Sustituto del maestro sin radio si el tacto falla: STM32U535CE
  (antes que ESP32-S3).
- **Reorganización actual/historia**: especificación viva en
  `docs/actual/`, este registro, y todo lo superado archivado en
  `docs/historia/` y `cad/historia/` sin borrar nada. Las rutas
  antiguas quedan como páginas de redirección.
- **Apps mezclador y ambiente** (ideas de Antonio): mezclador RGB
  3×3 por arrastres desde el centro; ambiente con fundido lento de
  paletas para dar luz a una habitación.
- **Micrófono en el módulo sonido: propuesta**, no decisión de
  hardware. Si se hace, procesado local y solo nivel/ritmo a la app,
  sin grabar ni transmitir audio; caso de uso: color al ritmo de la
  música.
- **Módulo presencia: solo idea futura anotada** (encender cuando
  pase alguien). Antonio aclaró que no se implemente todavía: sin
  API, sin app y sin simulador; la nota vive en
  `docs/actual/modulos.md` y en preguntas abiertas.

## 2026-12-31 · Formato de 25 mm

- Antonio fija **25 × 25 × 10 mm** por celda para maestro, esclavos
  y accesorios compatibles. Sustituye el formato de 20 × 20 × 8 mm.
  Se conserva la «L» exclusivamente en el maestro.
- Se mantienen los cinco contactos y el protocolo v0. El acople físico
  se define para el nuevo paso. Las [cotas y los estudios de óptica y
  energía local](actual/peso-y-mecanica.md#modelo-vigente) requieren
  prototipo. El maestro actual sigue sin batería interna.
