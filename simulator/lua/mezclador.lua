-- Mezclador de color 3x3: todo el panel muestra el color actual
-- y el centro va marcado en blanco mezclado con ese color.
-- Arrastrar desde el centro:
--   izquierda +rojo    derecha +azul    arriba +verde
--   abajo -luminosidad
-- El movimiento contrario disminuye: izquierda->centro -rojo,
-- derecha->centro -azul, arriba->centro -verde y
-- abajo->centro +luminosidad.
local r, g, b = 96, 96, 96
local lum = 0.6
local STEP, LUM_STEP = 32, 0.1
local held = {}
local last = nil -- última celda del arrastre {x=,y=}
local last_release_ms = -1000

local function clamp(v, lo, hi) return math.max(lo, math.min(hi, v)) end
local function center()
  local s = tacmag.shape()
  return math.floor(s.width / 2), math.floor(s.height / 2)
end
local function hex(rr, gg, bb)
  return string.format("#%02x%02x%02x",
    math.floor(rr + 0.5), math.floor(gg + 0.5), math.floor(bb + 0.5))
end
local function render()
  local cx, cy = center()
  for _, pixel in ipairs(tacmag.pixels()) do
    if pixel.x == cx and pixel.y == cy then
      -- Centro marcado: blanco teñido del color actual.
      tacmag.light(pixel, hex((r + 255) / 2 * lum,
        (g + 255) / 2 * lum, (b + 255) / 2 * lum))
    else
      tacmag.light(pixel, hex(r * lum, g * lum, b * lum))
    end
  end
end

local function gesture(from, to)
  local cx, cy = center()
  local fx, fy = from.x - cx, from.y - cy
  local tx, ty = to.x - cx, to.y - cy
  if fx == 0 and fy == 0 and tx == -1 and ty == 0 then r = clamp(r + STEP, 0, 255)
  elseif fx == -1 and fy == 0 and tx == 0 and ty == 0 then r = clamp(r - STEP, 0, 255)
  elseif fx == 0 and fy == 0 and tx == 1 and ty == 0 then b = clamp(b + STEP, 0, 255)
  elseif fx == 1 and fy == 0 and tx == 0 and ty == 0 then b = clamp(b - STEP, 0, 255)
  elseif fx == 0 and fy == 0 and tx == 0 and ty == -1 then g = clamp(g + STEP, 0, 255)
  elseif fx == 0 and fy == -1 and tx == 0 and ty == 0 then g = clamp(g - STEP, 0, 255)
  elseif fx == 0 and fy == 0 and tx == 0 and ty == 1 then lum = clamp(lum - LUM_STEP, 0.1, 1)
  elseif fx == 0 and fy == 1 and tx == 0 and ty == 0 then lum = clamp(lum + LUM_STEP, 0.1, 1)
  else return end
  tacmag.log(string.format("mezclador RGB %d %d %d lum %.1f", r, g, b, lum))
  render()
end

tacmag.on_touch(function(pixel)
  local sliding = next(held) ~= nil
    or (last ~= nil and tacmag.now_ms() - last_release_ms <= 150)
  if sliding and last and (last.x ~= pixel.x or last.y ~= pixel.y) then
    gesture(last, pixel)
  end
  held[pixel.id] = true
  last = { x = pixel.x, y = pixel.y }
end)
tacmag.on_release(function(pixel)
  held[pixel.id] = nil
  if next(held) == nil then last_release_ms = tacmag.now_ms() end
end)
tacmag.on_shape(render)
render()
