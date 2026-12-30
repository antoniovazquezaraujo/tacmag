-- Semáforo (panel 1x3 o 3x3): verde -> ámbar -> rojo, en ciclo.
-- Toque = botón de peatón: si está en verde, pasa a ámbar en 0,5 s
-- en vez de esperar el ciclo; el punto blanco marca la petición.
local state = "green"
local elapsed = 0
local pedestrian = false
local durations = { green = 4000, amber = 1000, red = 4000 }
local next_state = { green = "amber", amber = "red", red = "green" }
local colors = { red = "#ef4444", amber = "#f59e0b", green = "#22c55e" }
local order = { "red", "amber", "green" } -- de arriba abajo

local function render()
  local shape = tacmag.shape()
  for _, pixel in ipairs(tacmag.pixels()) do
    local band = math.min(3, math.floor(pixel.y * 3 / shape.height) + 1)
    local lamp = order[band]
    if lamp == state then
      tacmag.light(pixel, colors[lamp])
    else
      tacmag.light(pixel, colors[lamp], 0.08)
    end
  end
  if pedestrian then
    local corner = tacmag.pixel_at(0, 0)
    if corner then tacmag.light(corner, "#ffffff") end
  end
end

tacmag.every(100, function()
  elapsed = elapsed + 100
  local limit = durations[state]
  if state == "green" and pedestrian then limit = math.min(limit, 500) end
  if elapsed >= limit then
    state = next_state[state]
    elapsed = 0
    if state == "red" then pedestrian = false end
    render()
  end
end)

tacmag.on_touch(function()
  pedestrian = true
  render()
end)

tacmag.on_shape(render)
render()
