# Desarrollo de TacMag

`main` es la rama estable: documentación aceptada y simulador que funciona.

El trabajo nuevo se hace en ramas cortas desde `main`, por ejemplo:

- `dev/runtime-coordinado`
- `dev/api-lua`
- `dev/prototipo-fisico`
- `fix/<problema>`

Reglas:

1. No desarrollar directamente en `main` salvo correcciones mínimas acordadas.
2. Cada rama debe tener un objetivo claro y pruebas cuando toque código.
3. Antes de fusionar: ejecutar pruebas del simulador y revisar el diff.
4. Fusionar a `main` solo cuando el cambio esté entendido y funcione.
5. Borrar la rama tras fusionarla si ya no aporta nada.
