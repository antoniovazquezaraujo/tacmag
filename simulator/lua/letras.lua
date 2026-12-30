-- Letras: el maestro calcula el texto y ordena luces.
-- tacmag.text centra el texto en la caja envolvente de la forma:
-- vertical siempre, y horizontal si el texto cabe en el ancho
-- (entonces offset se ignora y no hay desplazamiento). Solo si no
-- cabe, offset lo desplaza en ciclo, centrado vertical igual.
local text = "HOLA"
local offset = 0

local function render()
  tacmag.text(text, offset, "#4ade80")
end

tacmag.every(220, function()
  offset = offset + 1
  render()
end)

tacmag.on_shape(render)
render()
