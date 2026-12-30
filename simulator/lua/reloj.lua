-- Reloj: muestra HH y MM alternando cada 2 s (panel recomendado 7x5).
-- Toque en la mitad izquierda: +1 hora. Mitad derecha: +1 minuto.
--
-- Hueco de API: no hay hora de pared ni RTC en tacmag. La app arranca
-- a las 12:00 y cuenta con temporizadores; al apagar se pierde la hora
-- y la deriva es la del reloj del maestro. Cuando exista una fuente de
-- hora (RTC, radio, USB), esta app debería leerla en vez de contar.
local hour, minute, second = 12, 0, 0
local show_hours = true

local function render()
  if show_hours then
    tacmag.text(string.format("%02d", hour), 0, "#22d3ee")
  else
    tacmag.text(string.format("%02d", minute), 0, "#4ade80")
  end
end

tacmag.every(1000, function()
  second = second + 1
  if second >= 60 then
    second = 0
    minute = minute + 1
    if minute >= 60 then
      minute = 0
      hour = (hour + 1) % 24
    end
    render()
  end
end)

tacmag.every(2000, function()
  show_hours = not show_hours
  render()
end)

tacmag.on_touch(function(pixel)
  local shape = tacmag.shape()
  if pixel.x * 2 < shape.width then
    hour = (hour + 1) % 24
    show_hours = true
  else
    minute = (minute + 1) % 60
    second = 0
    show_hours = false
  end
  render()
end)

tacmag.on_shape(render)
render()
