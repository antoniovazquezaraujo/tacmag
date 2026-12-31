-- Presencia: luz ambiente que se enciende cuando alguien pasa.
-- Con módulo presencia: panel apagado en reposo; on_motion enciende
-- 30 s (cada paso renueva) y los últimos 5 s se apaga fundiendo.
-- Sin módulo degrada a luz ambiente tenue permanente: no puede
-- saber si pasa alguien, pero nunca queda inútil ni finge detectar.
-- Un toque también enciende/renueva, como mando manual.
local HOLD_MS = 30000
local FADE_MS = 5000
local TICK_MS = 250
local BRIGHTNESS = 0.65
local DEGRADED_BRIGHTNESS = 0.35
local colors = {
  { 255, 150, 80 }, { 240, 100, 110 }, { 150, 110, 220 },
  { 90, 190, 210 }, { 140, 220, 140 },
}
local phase = 0
local last_ms = nil
local off_at_ms = nil
local has_presence = tacmag.presence and tacmag.presence.available()

local function smooth(t) return t * t * (3 - 2 * t) end

local function color_at(p)
  local n = #colors
  local i = math.floor(p) % n
  local t = smooth(p - math.floor(p))
  local a, b = colors[i + 1], colors[(i + 1) % n + 1]
  return a[1] + (b[1] - a[1]) * t,
         a[2] + (b[2] - a[2]) * t,
         a[3] + (b[3] - a[3]) * t
end

local function envelope(now)
  if not has_presence then return DEGRADED_BRIGHTNESS end
  if not off_at_ms or now >= off_at_ms then return 0 end
  local left = off_at_ms - now
  if left >= FADE_MS then return BRIGHTNESS end
  return BRIGHTNESS * left / FADE_MS
end

local function render()
  local now = tacmag.now_ms()
  local level = envelope(now)
  for _, pixel in ipairs(tacmag.pixels()) do
    if level <= 0 then
      tacmag.off(pixel)
    else
      local offset = (pixel.x * 0.7 + pixel.y) * 0.015
      local r, g, b = color_at(phase + offset)
      tacmag.light(pixel, string.format("#%02x%02x%02x",
        math.floor(r * level + 0.5),
        math.floor(g * level + 0.5),
        math.floor(b * level + 0.5)))
    end
  end
end

local function wake(source, level)
  off_at_ms = tacmag.now_ms() + HOLD_MS
  tacmag.log("presencia " .. source .. " " ..
    string.format("%.2f", level or 1))
  render()
end

tacmag.every(TICK_MS, function()
  local now = tacmag.now_ms()
  if last_ms then phase = phase + ((now - last_ms) / 1000) / 24 end
  last_ms = now
  render()
end)
if tacmag.presence then
  tacmag.presence.on_motion(function(level) wake("movimiento", level) end)
end
tacmag.on_capability(function(cap, present)
  if cap ~= "presence" then return end
  has_presence = present
  off_at_ms = nil
  tacmag.log("presencia modulo " .. (present and "si" or "no"))
  render()
end)
tacmag.on_touch(function() if has_presence then wake("toque", 1) end end)
tacmag.on_shape(render)
if not has_presence then
  tacmag.log("presencia sin modulo: ambiente tenue permanente")
end
render()
