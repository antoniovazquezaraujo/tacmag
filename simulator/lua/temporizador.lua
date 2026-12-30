-- Temporizador de cocina (panel recomendado 7x6: dígitos + barra).
-- Toque izquierda: +30 s (máx. 10 min). Toque derecha: arranca/pausa.
-- Al llegar a cero parpadea en rojo y pide un pitido al módulo sonido
-- si lo hay; sin módulo, la alarma es solo luz (sound.note devuelve
-- false, no es error). Toque durante la alarma: la apaga.
local remaining = 0   -- segundos
local total = 0       -- para la barra de progreso
local running = false
local alarm = false

local function render()
  if alarm then
    for _, pixel in ipairs(tacmag.pixels()) do
      tacmag.blink(pixel, "#ef4444", 500)
    end
    return
  end
  local label
  if remaining > 99 then
    label = string.format("%d", math.ceil(remaining / 60)) -- minutos
  else
    label = string.format("%d", remaining)                  -- segundos
  end
  tacmag.text(label, 0, running and "#f59e0b" or "#e2e8f0")
  -- Barra de progreso en la fila inferior.
  local shape = tacmag.shape()
  if shape.height >= 6 and total > 0 then
    local filled = math.floor(shape.width * remaining / total + 0.5)
    for x = 0, shape.width - 1 do
      local pixel = tacmag.pixel_at(x, shape.height - 1)
      if pixel then
        if x < filled then tacmag.light(pixel, "#f59e0b")
        else tacmag.off(pixel) end
      end
    end
  end
end

tacmag.every(1000, function()
  if not running or alarm then return end
  remaining = remaining - 1
  if remaining <= 0 then
    remaining = 0
    running = false
    alarm = true
    tacmag.sound.note(880, 400, 1)
  end
  render()
end)

tacmag.on_touch(function(pixel)
  if alarm then
    alarm = false
    total = 0
    render()
    return
  end
  local shape = tacmag.shape()
  if pixel.x * 2 < shape.width then
    remaining = math.min(remaining + 30, 600)
    total = remaining
    running = false
  elseif remaining > 0 then
    running = not running
  end
  render()
end)

tacmag.on_shape(render)
render()
