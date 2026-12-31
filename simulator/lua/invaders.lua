-- Invaders más pequeño del mundo: panel 3x4. Las tres filas
-- superiores son el campo; la inferior son los botones
-- izquierda / disparo / derecha y también la nave (cian brillante
-- sobre el botón que ocupa). Los invaders aparecen por arriba y
-- bajan; al dispararles explotan a plena intensidad y desaparecen.
-- Si uno llega a la fila de la nave, fin: todo rojo, puntuación en
-- el registro y toque para reiniciar. Cada 5 derribos sube el nivel
-- y bajan más rápido.
local ship = 1 -- columna 0..2
local invaders = {} -- {x=, y=}
local bullet = nil -- {x=, y=}
local explosions = {} -- {x=, y=, ttl=}
local score = 0
local phase = "play" -- play | over
local tick = 0
local over_at = 0
local seeded = false

local function level() return math.floor(score / 5) + 1 end
local function valid()
  local s = tacmag.shape()
  return s.width == 3 and s.height == 4 and #tacmag.pixels() == 12
end
local function invader_at(x, y)
  for i, inv in ipairs(invaders) do
    if inv.x == x and inv.y == y then return i end
  end
  return nil
end
local function spawn()
  -- El primero sale por el centro para que la partida se entienda
  -- al abrirla; los demás, al azar en una columna libre arriba.
  local cols = { 1, 0, 2 }
  if score > 0 or #invaders > 0 then
    local start = math.random(0, 2)
    cols = { start, (start + 1) % 3, (start + 2) % 3 }
  end
  for _, x in ipairs(cols) do
    if not invader_at(x, 0) then
      invaders[#invaders + 1] = { x = x, y = 0 }
      return
    end
  end
end
local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    local x, y = pixel.x, pixel.y
    if phase == "over" then
      tacmag.light(pixel, "#ef4444")
    elseif y == 3 then
      if x == ship then tacmag.light(pixel, "#22d3ee")
      elseif x == 1 then tacmag.light(pixel, "#f59e0b", 0.35)
      else tacmag.light(pixel, "#3b82f6", 0.35) end
    else
      local boom = false
      for _, e in ipairs(explosions) do
        if e.x == x and e.y == y then boom = true end
      end
      if boom then tacmag.light(pixel, "#ffffff")
      elseif invader_at(x, y) then tacmag.light(pixel, "#22c55e", 0.65)
      elseif bullet and bullet.x == x and bullet.y == y then
        tacmag.light(pixel, "#fde68a")
      else tacmag.off(pixel) end
    end
  end
end
local function restart()
  ship = 1; invaders = {}; bullet = nil; explosions = {}
  score = 0; phase = "play"; tick = 0
  spawn(); render()
  tacmag.log("invaders: nueva partida")
end
local function hit()
  if not bullet then return end
  local i = invader_at(bullet.x, bullet.y)
  if not i then return end
  explosions[#explosions + 1] = { x = bullet.x, y = bullet.y, ttl = 3 }
  table.remove(invaders, i)
  bullet = nil
  score = score + 1
  tacmag.sound.note(880, 120, 1)
  tacmag.log(string.format("invaders: derribado, puntos %d nivel %d",
    score, level()))
end

tacmag.every(100, function()
  if phase ~= "play" or not valid() then return end
  tick = tick + 1
  for i = #explosions, 1, -1 do
    explosions[i].ttl = explosions[i].ttl - 1
    if explosions[i].ttl <= 0 then table.remove(explosions, i) end
  end
  if bullet and tick % 2 == 0 then
    bullet.y = bullet.y - 1
    if bullet.y < 0 then bullet = nil else hit() end
  end
  local descend_every = math.max(5, 14 - level())
  if tick % descend_every == 0 then
    for _, inv in ipairs(invaders) do inv.y = inv.y + 1 end
    for _, inv in ipairs(invaders) do
      if inv.y >= 3 then
        phase = "over"; over_at = tacmag.now_ms(); bullet = nil
        tacmag.sound.note(160, 500, 1)
        tacmag.log(string.format(
          "invaders: fin, puntos %d. Toque para reiniciar", score))
        render(); return
      end
    end
    hit() -- un invader puede bajar sobre el disparo
  end
  if tick % 24 == 0 and #invaders < 3 then spawn() end
  render()
end)

tacmag.on_touch(function(pixel)
  if not valid() then return end
  if not seeded then
    math.randomseed(tacmag.now_ms()); seeded = true
  end
  if phase == "over" then
    if tacmag.now_ms() - over_at >= 600 then restart() end
    return
  end
  if pixel.y ~= 3 then return end -- solo botones de la fila inferior
  if pixel.x == 0 then ship = math.max(0, ship - 1)
  elseif pixel.x == 2 then ship = math.min(2, ship + 1)
  elseif not bullet then
    bullet = { x = ship, y = 2 }
    tacmag.sound.note(1200, 60, 1)
    hit()
  end
  render()
end)
tacmag.on_shape(render)
spawn()
render()
