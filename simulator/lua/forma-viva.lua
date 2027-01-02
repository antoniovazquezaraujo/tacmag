-- La aplicación adapta sus colores a la geometría realmente descubierta.
local enabled = true
local function render()
  local s = tacmag.shape()
  for _, p in ipairs(tacmag.pixels()) do
    if not enabled then
      tacmag.off(p)
    elseif p.x == 0 or p.y == 0 or p.x == s.width-1 or p.y == s.height-1 then
      tacmag.light(p, "#2255ff", 0.65)
    else
      tacmag.breathe(p, "#00ffaa", 2400)
    end
  end
  tacmag.log("Forma: " .. s.width .. " x " .. s.height .. " / " .. s.count .. " pixeles")
end
tacmag.on_touch(function() enabled = not enabled; render() end)
tacmag.on_shape(render)
render()
