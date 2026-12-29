# Presupuesto del prototipo físico inicial

Prototipo feo de cinco piezas con ESP32-C3 en maestro y esclavos. Precios
orientativos en euros para España/UE, sin herramientas de taller. Antes de
pedir hay que verificar enlaces, stock, envío e impuestos.

## Lista de compra

| Cantidad | Qué pedir | Para qué | Presupuesto |
| ---: | --- | --- | ---: |
| 5 | Placas de desarrollo ESP32-C3 SuperMini o equivalente USB-C | Maestro y esclavos con mismo chip | 25–40 € en pack |
| 1 | Tira o módulo LED RGB WS2812B, o 10 LED RGB direccionables | Luz de cada píxel y repuestos | 8–15 € |
| 5–10 | Módulos táctiles capacitivos TTP223 | El ESP32-C3 no tiene tacto propio; un módulo por píxel, alimentado a 3,3 V | 5–10 € |
| 40 | Imanes pequeños de neodimio, aprox. 5×2/5×3 mm o 10×3 mm según carcasa | Dos por lado y pieza | 10–20 € |
| 100 | Pogo pins o contactos elásticos pequeños | Cinco contactos por lado: `+ D GND D +` | 10–25 € |
| 1 lote | Placa perforada/protoboard, cables, conectores, resistencias, condensadores, diodos/protección | Montaje, datos, energía y protección | 15–30 € |
| 1 | Batería LiPo pequeña + módulo carga/protección, o powerbank USB | Maestro portátil; opcional en primera prueba | 10–20 € |
| 1 lote | Metacrilato difusor, lámina translúcida, PLA/filamento o cajas pequeñas | Carcasa y superficie táctil | 10–25 € |
| 1 lote | Cinta de cobre, lámina conductora o PCB fina | Electrodo capacitivo bajo el difusor | 5–10 € |
| — | Envíos | Varias tiendas | 10–25 € |

## Total estimado

- **Versión mínima sin batería ni carcasa bonita:** 70–110 €.
- **Prototipo completo de cinco piezas:** 100–180 €.
- **Si ya tienes cables, resistencias, soldador y material de carcasa:**
  puede bajar a 60–100 €.

## Herramientas necesarias

Si no las tienes, no están incluidas arriba:

- soldador y estaño;
- multímetro;
- cables USB-C y cargador/fuente 5 V;
- pelacables, alicates y pinzas;
- opcional: fuente de laboratorio con límite de corriente, muy recomendable
  para probar alimentación entre píxeles sin quemar placas;
- opcional: impresora 3D o acceso a una para carcasas.

## Orden de compra recomendado

1. Primero solo placas ESP32-C3, LED y material básico de conexión.
2. Probar dos piezas con cables: alimentación, datos, toque y LED.
3. Después pedir imanes, pogo pins y material de carcasa cuando el enlace
   eléctrico funcione.
4. Batería al final, cuando sepamos consumo real.

Así evitamos gastar en mecánica antes de validar que dos píxeles se hablan y
se alimentan sin reiniciarse.
