-- Un solo píxel maestro: interruptor y señalizador.
local mode = 0
local modes = {"off", "warm", "breathe", "sos", "traffic"}

local function render()
  local pixel = tacmag.pixels()[1]
  if pixel then
    tacmag.pattern(pixel, modes[mode + 1])
  end
end

tacmag.on_touch(function()
  mode = (mode + 1) % #modes
  render()
end)

render()
