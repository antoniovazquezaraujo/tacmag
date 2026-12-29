-- Letras desplazándose: el maestro calcula el texto y ordena luces.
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
