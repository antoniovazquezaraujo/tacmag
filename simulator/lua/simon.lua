-- Simon (panel 2x2 o mayor, cuatro cuadrantes de color).
-- Al abrirlo, los cuadrantes se encienden por turnos (modo atracción).
-- Toque para empezar: la secuencia se reproduce y hay que repetirla
-- tocando los cuadrantes; cada ronda añade un paso. Fallo: todo rojo
-- y toque para reintentar. Pitido por cuadrante si hay módulo sonido.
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

local function quadrant(pixel)
  local shape = tacmag.shape()
  local right = pixel.x * 2 >= shape.width and 1 or 0
  local bottom = pixel.y * 2 >= shape.height and 2 or 0
  return right + bottom + 1
end

local function render(flash)
  for _, pixel in ipairs(tacmag.pixels()) do
    local q = quadrant(pixel)
    if phase == "over" then
      tacmag.light(pixel, "#ef4444")
    elseif q == flash then
      tacmag.light(pixel, colors[q])
    else
      tacmag.light(pixel, colors[q], 0.12)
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
    attract = attract % 4 + 1
    render(attract)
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
    if not seeded then
      math.randomseed(tacmag.now_ms())
      seeded = true
    end
    new_game()
    return
  end
  if phase ~= "input" then return end
  local q = quadrant(pixel)
  render(q)
  tacmag.sound.note(notes[q], 200, 1)
  if q ~= sequence[input_index] then
    phase = "over"
    render(nil)
    return
  end
  input_index = input_index + 1
  if input_index > #sequence then
    sequence[#sequence + 1] = math.random(1, 4)
    -- Pausa breve antes de reproducir la ronda siguiente: el
    -- temporizador de playback arranca en el siguiente tick.
    phase = "playback"
    play_index = 0
    showing = true -- el primer tick apaga, sube a 1 y empieza de verdad
    render(nil)
  end
end)

tacmag.on_shape(function() render(phase == "idle" and attract or nil) end)
render(attract)
