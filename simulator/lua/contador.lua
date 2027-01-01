-- Un toque suma; dos toques antes de 280 ms reinician el contador.
-- Se usan temporizadores de un solo disparo: la espera no bloquea Lua.
local count, pending, serial = 0, false, 0
local function render()
  local p = tacmag.pixels()[1]
  if p then
    if count == 0 then tacmag.off(p)
    else tacmag.light(p, "#00ff88", count / 10) end
  end
  tacmag.log("Contador: " .. count .. "/10")
end
tacmag.on_release(function(pixel, ms)
  if ms >= 600 then return end
  serial = serial + 1
  local current = serial
  if pending then
    pending = false
    count = 0
    render()
    return
  end
  pending = true
  tacmag.after(280, function()
    if current ~= serial then return end
    pending = false
    count = math.min(count + 1, 10)
    render()
  end)
end)
render()
