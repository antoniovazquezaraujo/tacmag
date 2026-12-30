-- Dibujo libre: cada toque cicla el color de esa celda
-- (apagado -> cian -> rosa -> verde -> ámbar -> apagado).
-- El estado es por celda, no por pieza: si la forma cambia, el
-- dibujo se queda en sus coordenadas.
--
-- Hueco de API: on_touch avisa al pulsar, sin soltar ni arrastre,
-- así que no se puede pintar deslizando el dedo ni borrar con
-- toque largo. Cada píxel se toca de uno en uno.
local palette = { nil, "#22d3ee", "#f472b6", "#4ade80", "#f59e0b" }
local canvas = {} -- clave "x,y" -> índice de paleta

local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    local color = palette[canvas[pixel.x .. "," .. pixel.y] or 1]
    if color then tacmag.light(pixel, color)
    else tacmag.off(pixel) end
  end
end

tacmag.on_touch(function(pixel)
  local key = pixel.x .. "," .. pixel.y
  canvas[key] = (canvas[key] or 1) % #palette + 1
  render()
end)

tacmag.on_shape(render)
render()
