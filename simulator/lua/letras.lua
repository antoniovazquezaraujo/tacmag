-- Letras: marquesina de caracteres completos (fuente 3x5 de tacmag.text).
-- Cambia esta palabra para personalizar el cartel.
local text = "HOLA"
local color = "#4ade80"
-- Una actualización de 40 píxeles puede tardar casi un segundo en la
-- malla real/simulada. No enviar el siguiente dibujo antes de terminar.
local dwell_ms = 2400
local first, capacity, last_draw = 1, 0, 0

local function render()
  if capacity == 0 then return end
  -- Si el texto cabe, queda fijo. Si no, avanza una letra completa:
  -- en 8x5: HO -> OL -> LA -> HO. Nunca se recorta un carácter.
  tacmag.text(text:sub(first, first + capacity - 1), 0, color)
  last_draw = tacmag.now_ms()
end

local function reshape()
  local s = tacmag.shape()
  first = 1
  if s.width < 3 or s.height < 5 or not s.is_rectangle then
    capacity = 0
    tacmag.clear()
    tacmag.log("Letras: monta un rectángulo de al menos 3x5.")
    return
  end
  capacity = math.min(#text, math.floor((s.width + 1) / 4))
  render()
end

tacmag.every(100, function()
  if capacity == 0 or capacity >= #text then return end
  if (tacmag.now_ms() - last_draw) % 4294967296 < dwell_ms then return end
  first = first + 1
  if first > #text - capacity + 1 then first = 1 end
  render()
end)
tacmag.on_shape(reshape)
reshape()
