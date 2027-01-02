-- Letras: marquesina de una columna por paso.
-- Cambia la palabra y el color para personalizar el cartel.
local text = "HOLA"
local color = "#4ade80"
-- Fuente 3x5, con una columna negra entre caracteres.
-- Coincide con tacmag.text; aquí guardamos el fotograma anterior
-- para enviar únicamente las luces que cambian.
local font = {
  ["A"] = "010101111101101",
  ["B"] = "110101110101110",
  ["C"] = "011100100100011",
  ["D"] = "110101101101110",
  ["E"] = "111100110100111",
  ["F"] = "111100110100100",
  ["G"] = "011100101101011",
  ["H"] = "101101111101101",
  ["I"] = "111010010010111",
  ["J"] = "001001001101010",
  ["K"] = "101110100110101",
  ["L"] = "100100100100111",
  ["M"] = "101111111101101",
  ["N"] = "101111111111101",
  ["O"] = "010101101101010",
  ["P"] = "110101110100100",
  ["Q"] = "010101101110011",
  ["R"] = "110101110101101",
  ["S"] = "011100010001110",
  ["T"] = "111010010010010",
  ["U"] = "101101101101111",
  ["V"] = "101101101101010",
  ["W"] = "101101111111101",
  ["X"] = "101101010101101",
  ["Y"] = "101101010010010",
  ["Z"] = "111001010100111",
  ["0"] = "111101101101111",
  ["1"] = "010110010010111",
  ["2"] = "110001010100111",
  ["3"] = "110001010001110",
  ["4"] = "101101111001001",
  ["5"] = "111100110001110",
  ["6"] = "011100110101010",
  ["7"] = "111001010010010",
  ["8"] = "010101010101010",
  ["9"] = "010101011001110",
  [" "] = "000000000000000",
  ["!"] = "010010010000010",
  ["?"] = "110001010000010",
  ["."] = "000000000000010",
  ["-"] = "000000111000000",
}
local slots, shown, width, height, offset, last_draw = {}, {}, 0, 0, 0, 0
local columns = #text * 4 - 1
local period_ms = 1500
local valid = false
local signature = nil

local function lit(p)
  local row = p.y - math.floor((height - 5) / 2)
  if row < 0 or row >= 5 then return false end
  local col = p.x + offset
  if columns <= width then col = p.x - math.floor((width - columns) / 2)
  else col = col % (columns + width + 1) end
  if col < 0 or col >= columns or col % 4 == 3 then return false end
  local char = text:sub(math.floor(col / 4) + 1, math.floor(col / 4) + 1):upper()
  local glyph = font[char] or font["?"]
  local i = row * 3 + col % 4 + 1
  return glyph:sub(i,i) == "1"
end

local function draw()
  local complete = true
  for _,p in ipairs(slots) do
    local on = valid and lit(p)
    if shown[p.id] ~= on then
      local ok
      if on then ok = tacmag.light(p, color) else ok = tacmag.off(p) end
      if ok then shown[p.id] = on else complete = false end
    end
  end
  last_draw = tacmag.now_ms()
  return complete
end

local pending = false
local function reshape()
  local s = tacmag.shape()
  local pixels, keys = tacmag.pixels(), {}
  for _,p in ipairs(pixels) do keys[#keys+1] = p.id .. ":" .. p.x .. "," .. p.y end
  table.sort(keys)
  local next_signature = table.concat(keys, ";")
  if signature == next_signature then return end
  signature = next_signature
  slots, shown, width, height, offset = pixels, {}, s.width, s.height, 0
  valid = width >= 3 and height >= 5 and s.is_rectangle
  -- En paneles grandes dejamos más tiempo a la propagación.
  period_ms = math.max(1500, 40 * s.count - 100)
  if not valid then tacmag.log("Letras: monta un rectángulo de al menos 3x5.") end
  pending = not draw()
end

tacmag.every(50, function()
  if (tacmag.now_ms() - last_draw) % 4294967296 < period_ms then return end
  if pending then pending = not draw(); return end
  if not valid or columns <= width then return end
  offset = (offset + 1) % (columns + width + 1)
  pending = not draw()
end)
tacmag.on_shape(reshape)
reshape()
