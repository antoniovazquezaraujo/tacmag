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

## MCP remoto para clientes de IA en el móvil

`remote.mjs` proporciona un servidor MCP HTTP stateless, sin llamadas a modelos,
almacenamiento de usuario ni acceso a dispositivos. Alojado detrás de la
autenticación de un servicio compatible, puede registrarse como conector en
una cuenta de IA propia. Herramientas: tacmag_api, tacmag_examples,
tacmag_example y tacmag_project. La última valida los campos del proyecto
y devuelve un enlace de importación a Studio; no ejecuta Lua en el servidor.
En el enlace el código y la malla viajan en un fragmento, no se envían a
Studio como parámetros HTTP; no compartas enlaces a programas privados.
Si supera el límite de 12.000 caracteres, devuelve JSON para pegar o abrir.

Compila el Worker autónomo indicando la URL HTTPS del Studio autorizado:
```sh
node mcp/build-remote.mjs worker/index.js https://tu-studio.example/studio/index.html
node --test mcp/remote.test.mjs
```

El conector de prueba puede alojarse como un servicio separado del Studio
estático; así no se rompe la demo ni se necesita modelo en el servidor.
Exige autenticación del proveedor de alojamiento antes de hacerlo accesible
a usuarios externos. No habilita la gestión ni instalación USB remotamente.
Para una IA sin MCP, el móvil puede copiar/compartir la petición de Studio
y pegar la respuesta; el usuario revisa el contenido antes de importarlo.

## Camino hacia el producto

1. **Actual:** Studio ejecuta Lua real; el MCP local simula y construye paquetes.
   El MCP remoto permite crear enlaces de proyecto desde clientes compatibles.
2. **Instalación local:** Web Serial (PC) y WebUSB experimental (Android) eligen
   el dispositivo, comprueban maestro, catálogo, hash y transfieren
   únicamente bajo control del usuario. Activación separada; no hay
   instalación automática por un modelo. Falta prueba física (#30).
3. **Próximos pasos:** comprobar soporte de cada cliente móvil, crear un flujo
   autenticado para catálogo/compartir proyectos si se necesita y medir el
   hardware real. No almacenar claves de los modelos en el navegador ni
   pagar inferencia para usuarios.
4. **Catálogo e interfaz:** documentar gestos y señales como widgets
   reutilizables; portar el selector de un píxel y probar paridad Lua/firmware.

Una simulación correcta solo comprueba el escenario probado; el circuito,
consumo, contactos y óptica se validan en banco.
