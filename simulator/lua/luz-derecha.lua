-- El píxel tocado no se ilumina: cambia el estado de su vecino derecho.
local active = {}
tacmag.on_touch(function(pixel)
  local right = tacmag.pixel_at(pixel.x + 1, pixel.y)
  if not right then
    tacmag.log("No hay ningún píxel a la derecha")
    return
  end
  active[right.id] = not active[right.id]
  if active[right.id] then
    tacmag.light(right, "#22d3ee", 0.6)
  else
    tacmag.off(right)
  end
end)
