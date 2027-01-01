# MCP local de TacMag (experimental)

Este servidor MCP permite a un modelo consultar la API real, obtener ejemplos
y ejecutar sus propias aplicaciones Lua contra el mismo motor WASM de Studio.
No llama a ningún proveedor de IA: se conecta al cliente MCP que el usuario
elija, por stdio. No necesita claves API ni equipo físico.

```sh
cd mcp
npm ci
npm test
npm start
```

Configurar el cliente MCP con el comando `node` y la ruta absoluta a
`mcp/server.mjs`. Un ejemplo genérico de configuración (ajustar a la
sintaxis del cliente):

```json
{"mcpServers":{"tacmag":{"command":"node","args":["/ruta/tacmag/mcp/server.mjs"]}}}
```

Herramientas:
- `tacmag_api`: consulta la referencia Lua y los límites.
- `tacmag_examples`: inventario de ejemplos y malla sugerida.
- `tacmag_example`: código fuente junto con la geometría.
- `tacmag_simulate`: carga y ejecuta Lua real, acepta secuencias de tocar,
  soltar, esperar, añadir y retirar; devuelve RGB, registro y hash del paquete.
- `tacmag_package`: repite la prueba y devuelve el paquete v1 en base64, su
  hash y el resultado. No instala nada.

Por ejemplo: «Haz que al tocar a la izquierda se ilumine el píxel de la
derecha, comprueba los resultados, y devuelve el paquete cuando esté probado».
El modelo debe leer primero la API, generar Lua, probar un toque y verificar
el RGB del vecino. En Lua las coordenadas son relativas a la forma descubierta;
las entradas MCP son las posiciones 0–7 de la rejilla virtual.

Requiere Node.js 22.12 o posterior, según las dependencias del SDK.

## Camino hacia el producto

1. **Actual:** el navegador ejecuta Lua real; las herramientas MCP simulan de
   manera aislada en el ordenador y construyen paquetes, sin permisos externos.
2. **Creación móvil con IA:** interfaz de conversación conectada al modelo
   elegido, con un identificador de proyecto explícito, edición del código
   y malla editable. Un servicio MCP autenticado puede exponer proyectos
   autorizados, aplicar una propuesta reproducible y recuperar los resultados
   de pruebas. No exponer el stdio local a Internet ni claves en el navegador.
3. **Puente hacia el equipo:** conservar el paquete probado, elegir de forma
   explícita el destino, comprobar identidad, versión y catálogo, instalar
   por USB-C, verificar contenido y activar con confirmación; conservar
   aplicación anterior y recuperarla si falla. Reutilizar el cliente USB
   existente (protocolo v1), no enviar comandos externos sin permiso.
   El hardware y la app nativa/puente para móviles se deben validar:
   el navegador móvil no ofrece acceso serial uniforme. Estudiar USB host
   Android o un puente local con autorización y luego una alternativa radio.
4. **Catálogo e interfaz:** documentar gestos y señales como widgets
   reutilizables; portar el selector de un píxel y probar paridad Lua/firmware.
   Añadir más aplicaciones con tests de comportamiento, no solo pantallas.

No se declara completada la instalación física ni integración de un modelo
en el móvil. Una simulación correcta solo comprueba el escenario probado;
el circuito, consumo, contactos y óptica se validan en banco.
