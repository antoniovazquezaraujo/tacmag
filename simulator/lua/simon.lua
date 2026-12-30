-- Simon (panel 2x2 o mayor, cuatro cuadrantes de color), como el
-- juguete real: en reposo todo el panel está en negro, apagado.
-- Al abrirlo, los cuadrantes destellan por turnos con apagado entre
-- destello y destello (modo atracción). Toque para empezar: la
-- secuencia destella (encendido/apagado) y hay que repetirla; cada
-- cuadrante se enciende al pulsarlo y se apaga al soltarlo, y la
-- ronda siguiente no empieza hasta soltar. Fallo: al soltar, todo
-- rojo un instante y vuelta a negro; toque para reintentar. Pitido
-- por cuadrante si hay módulo sonido.
--
-- Hueco de API: como en dado.lua, la entropía sale de sembrar
-- math.random con now_ms() del toque que empieza la partida.
local colors = { "#ef4444", "#22c55e", "#3b82f6", "#f59e0b" }
local notes = { 330, 392, 494, 587 }
local sequence = {}
local phase = "idle" -- idle | playback | input | over
local play_index = 1
local showing = false
local input_index = 1
local seeded = false
local attract = 1
local attract_on = true
local held = {} -- pixel.id -> cuadrante pulsado ahora mismo
local pending = nil -- "next" | "over": se aplica al soltar el dedo
local fail_flash = false

local function quadrant(pixel)
  local shape = tacmag.shape()
  local right = pixel.x * 2 >= shape.width and 1 or 0
  local bottom = pixel.y * 2 >= shape.height and 2 or 0
  return right + bottom + 1
end

-- Los cuatro cuadrantes deben tener al menos un píxel: con una
-- forma en L la secuencia podría pedir el que no existe.
local function quadrants_complete()
  local seen = {}
  for _, pixel in ipairs(tacmag.pixels()) do seen[quadrant(pixel)] = true end
  return seen[1] and seen[2] and seen[3] and seen[4]
end

local function held_quadrant(q)
  for _, hq in pairs(held) do
    if hq == q then return true end
  end
  return false
end

-- Solo luce lo que está destellando o pulsado; el resto, apagado.
local function render(flash)
  for _, pixel in ipairs(tacmag.pixels()) do
    local q = quadrant(pixel)
    if fail_flash then
      tacmag.light(pixel, "#ef4444")
    elseif q == flash or held_quadrant(q) then
      tacmag.light(pixel, colors[q])
    else
      tacmag.off(pixel)
    end
  end
end

local function start_playback()
  phase = "playback"
  play_index = 1
  showing = false
  render(nil)
end

local function new_game()
  sequence = { math.random(1, 4) }
  start_playback()
end

tacmag.every(400, function()
  if phase == "idle" then
    if attract_on then
      attract_on = false
      render(nil) -- negro entre destello y destello
    else
      attract = attract % 4 + 1
      attract_on = true
      render(attract)
    end
    return
  end
  if phase ~= "playback" then return end
  if showing then
    showing = false
    play_index = play_index + 1
    render(nil)
    if play_index > #sequence then
      phase = "input"
      input_index = 1
    end
  else
    showing = true
    local q = sequence[play_index]
    render(q)
    tacmag.sound.note(notes[q], 250, 1)
  end
end)

tacmag.on_touch(function(pixel)
  if phase == "idle" or phase == "over" then
    if fail_flash or not quadrants_complete() then return end
    if not seeded then
      math.randomseed(tacmag.now_ms())
      seeded = true
    end
    new_game()
    return
  end
  if phase ~= "input" or pending then return end
  local q = quadrant(pixel)
  held[pixel.id] = q
  render(nil) -- enciende el cuadrante mientras se mantiene pulsado
  tacmag.sound.note(notes[q], 200, 1)
  if q ~= sequence[input_index] then
    pending = "over" -- el fallo se anuncia al soltar
    return
  end
  input_index = input_index + 1
  if input_index > #sequence then
    pending = "next" -- la ronda siguiente espera a soltar
  end
end)

tacmag.on_release(function(pixel)
  if not held[pixel.id] then return end
  held[pixel.id] = nil
  if next(held) ~= nil then
    render(nil)
    return
  end
  -- Último dedo levantado: todo a negro y se aplica lo pendiente.
  if pending == "over" then
    pending = nil
    phase = "over"
    fail_flash = true
    render(nil)
    tacmag.after(600, function()
      fail_flash = false
      if phase == "over" then render(nil) end
    end)
  elseif pending == "next" then
    pending = nil
    sequence[#sequence + 1] = math.random(1, 4)
    -- Pausa breve antes de reproducir la ronda siguiente: el
    -- temporizador de playback arranca en el siguiente tick.
    phase = "playback"
    play_index = 0
    showing = true -- el primer tick apaga, sube a 1 y empieza de verdad
    render(nil)
  else
    render(nil)
  end
end)

tacmag.on_shape(function()
  if not quadrants_complete() and phase ~= "idle" then
    phase = "idle"
    sequence = {}
    pending = nil
    fail_flash = false
    held = {}
  end
  render(phase == "idle" and attract_on and attract or nil)
end)
render(attract)
