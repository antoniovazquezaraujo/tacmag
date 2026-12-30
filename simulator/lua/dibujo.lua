-- Dibujo libre: tocar una celda cicla su color
-- (apagado -> cian -> rosa -> verde -> ámbar -> apagado) y ese
-- color queda como pincel: deslizando el dedo sin soltar se
-- pinta con él las celdas por las que pasa. Toque largo en
-- cualquier píxel borra todo el lienzo.
-- El estado es por celda, no por pieza: si la forma cambia, el
-- dibujo se queda en sus coordenadas.
local palette = { nil, "#22d3ee", "#f472b6", "#4ade80", "#f59e0b" }
local canvas = {} -- clave "x,y" -> índice de paleta
local held = {}   -- id de píxel -> true mientras el dedo está puesto
local brush = 2   -- índice de paleta del pincel (cian)

local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    local color = palette[canvas[pixel.x .. "," .. pixel.y] or 1]
    if color then tacmag.light(pixel, color)
    else tacmag.off(pixel) end
  end
end

local function any_held_except(id)
  for other in pairs(held) do
    if other ~= id then return true end
  end
  return false
end

tacmag.on_touch(function(pixel)
  local key = pixel.x .. "," .. pixel.y
  if any_held_except(pixel.id) then
    -- El dedo viene deslizando desde otro píxel: pintar, no ciclar.
    canvas[key] = brush
  else
    canvas[key] = (canvas[key] or 1) % #palette + 1
    brush = canvas[key]
  end
  held[pixel.id] = true
  render()
end)

tacmag.on_release(function(pixel)
  held[pixel.id] = nil
end)

tacmag.on_long_touch(function()
  canvas = {}
  render()
end)

tacmag.on_shape(render)
render()
