-- Dado (panel 3x3): toque para tirar, con animación de caras.
--
-- Hueco de API: math.random existe en el sandbox, pero tacmag no da
-- una fuente de entropía. Sembramos con now_ms() del primer toque
-- (el instante en que toca el usuario varía), que es lo mejor
-- disponible sin fingir: si el maestro arrancara siempre igual y el
-- toque llegara siempre en el mismo ms, la secuencia se repetiría.
local pips = {
  {5}, {1, 9}, {1, 5, 9}, {1, 3, 7, 9},
  {1, 3, 5, 7, 9}, {1, 3, 4, 6, 7, 9}
}
local face = 1
local rolling = 0 -- caras que quedan por mostrar en la animación
local seeded = false

local function render()
  local shape = tacmag.shape()
  local ox = math.max(0, math.floor((shape.width - 3) / 2))
  local oy = math.max(0, math.floor((shape.height - 3) / 2))
  local lit = {}
  for _, cell in ipairs(pips[face]) do lit[cell] = true end
  for _, pixel in ipairs(tacmag.pixels()) do
    local cell = tacmag.region_index(pixel, ox, oy, 3, 3)
    if cell ~= nil and lit[cell + 1] then
      tacmag.light(pixel, "#e2e8f0")
    else
      tacmag.off(pixel)
    end
  end
end

tacmag.every(90, function()
  if rolling <= 0 then return end
  rolling = rolling - 1
  face = math.random(1, 6)
  render()
end)

tacmag.on_touch(function()
  if rolling > 0 then return end
  if not seeded then
    math.randomseed(tacmag.now_ms())
    seeded = true
  end
  rolling = 8
end)

tacmag.on_shape(render)
render()
