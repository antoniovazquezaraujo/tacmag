-- Metrónomo (panel recomendado 7x5): péndulo en la fila superior,
-- BPM en dígitos, acento rojo cada 4 tiempos. Toque izquierda:
-- -5 BPM; derecha: +5 BPM (40..180). Clic si hay módulo sonido;
-- sin él, solo luz (sound.note devuelve false).
local bpm = 60
local beat = 0
local next_beat = nil -- ms según tacmag.now_ms()

local function interval()
  return math.floor(60000 / bpm)
end

local function render()
  tacmag.text(string.format("%d", bpm), 0, "#e2e8f0")
  local shape = tacmag.shape()
  if shape.width > 1 then
    -- Péndulo: va y viene por la fila superior con el tiempo.
    local span = shape.width - 1
    local pos = beat % (2 * span)
    if pos > span then pos = 2 * span - pos end
    local pixel = tacmag.pixel_at(pos, 0)
    if pixel then
      tacmag.light(pixel, beat % 4 == 0 and "#ef4444" or "#22d3ee")
    end
  end
end

tacmag.every(25, function()
  local now = tacmag.now_ms()
  if next_beat == nil then next_beat = now + interval() end
  -- now_ms es módulo 2^32: diferencia modular, vencido si < 2^31.
  local late = (now - next_beat) % 4294967296
  if late < 2147483648 then
    beat = beat + 1
    next_beat = (next_beat + interval()) % 4294967296
    if late >= interval() then
      next_beat = (now + interval()) % 4294967296 -- sin ráfaga de recuperación
    end
    tacmag.sound.note(beat % 4 == 0 and 1200 or 800, 60, 1)
    render()
  end
end)

tacmag.on_touch(function(pixel)
  local shape = tacmag.shape()
  if pixel.x * 2 < shape.width then
    bpm = math.max(40, bpm - 5)
  else
    bpm = math.min(180, bpm + 5)
  end
  render()
end)

tacmag.on_shape(render)
render()
