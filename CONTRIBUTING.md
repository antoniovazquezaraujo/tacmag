# Desarrollo de TacMag

Flujo acordado el 2026-12-30, con dos IAs trabajando en el repo y Antonio
decidiendo las fusiones.

## Ramas

- **`main`**: estable y protegida. Nadie sube directo; solo entra por PR
  desde `develop` cuando el conjunto está probado y entendido.
- **`develop`**: rama de integración. Aquí aterriza el trabajo diario,
  siempre vía PR desde ramas cortas.
- **Ramas cortas** desde `develop`:
  - `dev/<tema>` para trabajo nuevo (p. ej. `dev/api-lua`).
  - `fix/<problema>` para correcciones (p. ej. `fix/deep-informes-vecinos`).

`dev/prototipo-fisico` fue la rama de integración hasta el 2026-12-30;
`develop` nace de ella y la sustituye. Se conserva de momento como
referencia histórica.

## Reglas

1. No desarrollar ni subir directamente a `main`. Tampoco a `develop`:
   todo cambio entra por PR desde una rama corta.
2. Cada rama tiene un objetivo claro y, si toca código, tests que lo cubran.
3. Antes de abrir la PR: batería de tests en verde (simulador, firmware
   host, robustez) y diff revisado por quien lo escribió.
4. **Revisión cruzada**: quien no escribió la PR la revisa antes de
   fusionar — otra IA o Antonio. La revisión comprueba el diff y corre
   los tests con los cambios aplicados; el veredicto es fusionar,
   fusionar con cambios o no fusionar, con razones.
5. Antonio aprueba las fusiones. Una PR sin revisión cruzada no se fusiona
   salvo que Antonio lo diga expresamente.
6. De `develop` a `main` solo por PR, cuando el conjunto acumulado está
   probado. `main` siempre debe ser una versión que funciona.
7. Borrar la rama corta tras fusionarla si ya no aporta nada.
8. Nada se compra ni se hace público sin decisión expresa de Antonio.
