-- Ambiente: luz de habitación que cambia de color muy lentamente.
-- Fundido suave entre colores de una paleta (24 s por transición),
-- con una onda espacial lenta para que el panel no sea plano.
-- Toque corto: siguiente paleta. Toque largo: pausa/reanuda
-- (congela el color actual).
local palettes = {
  { name = "atardecer", colors = {
    { 255, 120, 60 }, { 220, 60, 90 }, { 120, 60, 160 }, { 255, 180, 90 } } },
  { name = "oceano", colors = {
    { 30, 120, 200 }, { 30, 200, 190 }, { 40, 80, 180 }, { 90, 220, 160 } } },
  { name = "bosque", colors = {
    { 60, 180, 90 }, { 160, 220, 80 }, { 30, 140, 120 }, { 220, 200, 90 } } },
  { name = "noche", colors = {
    { 70, 60, 180 }, { 160, 60, 200 }, { 50, 90, 220 }, { 200, 90, 160 } } },
}
local TRANSITION_S = 24
local TICK_MS = 250
local BRIGHTNESS = 0.55
local palette = 1
local phase = 0 -- posición en la paleta, en colores
local paused = false
local long_fired = false
local last_ms = nil

local function smooth(t) return t * t * (3 - 2 * t) end

local function color_at(p)
  local colors = palettes[palette].colors
  local n = #colors
  local i = math.floor(p) % n
  local t = smooth(p - math.floor(p))
  local a, b = colors[i + 1], colors[(i + 1) % n + 1]
  return a[1] + (b[1] - a[1]) * t,
         a[2] + (b[2] - a[2]) * t,
         a[3] + (b[3] - a[3]) * t
end

local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    -- Desfase espacial: la onda de color cruza el panel despacio.
    local offset = (pixel.x * 0.7 + pixel.y) * 0.015
    local r, g, b = color_at(phase + offset)
    tacmag.light(pixel, string.format("#%02x%02x%02x",
      math.floor(r * BRIGHTNESS + 0.5),
      math.floor(g * BRIGHTNESS + 0.5),
      math.floor(b * BRIGHTNESS + 0.5)))
  end
end

tacmag.every(TICK_MS, function()
  local now = tacmag.now_ms()
  if last_ms and not paused then
    phase = phase + ((now - last_ms) / 1000) / TRANSITION_S
    render()
  end
  last_ms = now
end)
tacmag.on_touch(function() long_fired = false end)
tacmag.on_long_touch(function()
  long_fired = true
  paused = not paused
  tacmag.log("ambiente " .. (paused and "pausa" or "sigue"))
  render()
end)
tacmag.on_release(function(_, ms)
  if long_fired or ms >= 600 then return end
  palette = palette % #palettes + 1
  tacmag.log("ambiente paleta " .. palettes[palette].name)
  render()
end)
tacmag.on_shape(render)
render()
