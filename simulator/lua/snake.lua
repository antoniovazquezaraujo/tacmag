-- Snake táctil. Cabeza verde clara, cuerpo verde, comida naranja.
-- Toca hacia donde quieras girar con respecto a la cabeza;
-- la distancia no importa. Una diagonal exacta no indica una dirección.
-- El primer toque inicia la partida. Un choque acaba en rojo;
-- si llenas el tablero, ganas (verde claro). Otro toque reinicia.
local HEAD, BODY, FOOD = "#a3ff75", "#22c55e", "#ff6633"
local field, width, height, shape_key = {}, 0, 0, ""
local body, food, painted = {}, nil, {}
local dx, dy, pending, score = 1, 0, nil, 0
local phase, clock, finished_at = "invalid", 0, 0

local function key(x,y) return x .. "," .. y end
local function same(a,b) return a and b and a.x == b.x and a.y == b.y end
local function elapsed(t) return (tacmag.now_ms() - t) % 4294967296 end
local function refresh_field()
  local s, pixels = tacmag.shape(), tacmag.pixels()
  local slots, ids = {}, {}
  for _,p in ipairs(pixels) do
    slots[key(p.x,p.y)] = p
    ids[#ids+1] = key(p.x,p.y) .. ":" .. p.id
  end
  table.sort(ids)
  local signature = table.concat(ids, ";")
  if signature == shape_key then return false end
  shape_key, field, width, height = signature, slots, s.width, s.height
  return true
end
local function valid()
  if width < 3 or height < 3 then return false end
  for y=0,height-1 do
    for x=0,width-1 do
      if not field[key(x,y)] then return false end
    end
  end
  return true
end
local function contains(p)
  for _,part in ipairs(body) do if same(part,p) then return true end end
  return false
end
local function spawn()
  local free = {}
  for y=0,height-1 do
    for x=0,width-1 do
      local p={x=x,y=y}
      if not contains(p) then free[#free+1]=p end
    end
  end
  food = #free>0 and free[math.random(1,#free)] or nil
end
local function render()
  -- Solo enviar los cambios: no repintar la red completa en cada paso.
  local next_colors = {}
  if phase=="over" or phase=="won" or phase=="invalid" then
    local col = phase=="over" and "#a02020" or phase=="won" and HEAD or "#503000"
    for k in pairs(field) do next_colors[k]=col end
  else
    if food then next_colors[key(food.x,food.y)]=FOOD end
    for i,part in ipairs(body) do
      next_colors[key(part.x,part.y)] = i==1 and HEAD or BODY
    end
  end
  for k,col in pairs(painted) do
    if not next_colors[k] and field[k] then tacmag.off(field[k]) end
  end
  for k,col in pairs(next_colors) do
    if painted[k]~=col then tacmag.light(field[k],col) end
  end
  painted=next_colors
end
local function restart()
  tacmag.all("#000000")
  painted, body, food, pending, score = {}, {}, nil, nil, 0
  dx,dy=1,0
  if not valid() then
    phase="invalid"
    tacmag.log("Snake: monta un rectángulo de al menos 3 x 3.")
  else
    local x,y=math.floor(width/2),math.floor(height/2)
    body={{x=x,y=y},{x=x-1,y=y}}
    food={x=x+1,y=y} -- primera comida accesible y fácil de entender
    phase="ready"
    tacmag.log("Snake: toca en la dirección que quieras avanzar.")
  end
  render()
end
local function finish(won)
  phase=won and "won" or "over"
  finished_at=tacmag.now_ms()
  tacmag.log(string.format("Snake: %s. Puntos: %d. Toca para reiniciar.",
    won and "victoria" or "fin",score))
  render()
end
local function move()
  if pending then dx,dy=pending.x,pending.y;pending=nil end
  local h=body[1]
  local new={x=h.x+dx,y=h.y+dy}
  if not field[key(new.x,new.y)] then finish(false);return end
  local eat=same(new,food)
  -- Se puede entrar en la celda de la cola si esta se retira en este paso.
  for i=1,#body-(eat and 0 or 1) do
    if same(new,body[i]) then finish(false);return end
  end
  table.insert(body,1,new)
  if eat then
    score=score+1
    tacmag.log("Snake: puntos "..score)
    if #body==width*height then finish(true);return end
    spawn()
  else
    table.remove(body)
  end
  render()
end

tacmag.on_shape(function()
  if refresh_field() then restart() end
end)
tacmag.on_touch(function(p)
  if phase=="invalid" then return end
  if phase=="over" or phase=="won" then
    if elapsed(finished_at)>=600 then restart() end
    return
  end
  local h=body[1]
  local sx,sy=p.x-h.x,p.y-h.y
  if math.abs(sx)==math.abs(sy) then return end
  local nx,ny=0,0
  if math.abs(sx)>math.abs(sy) then nx=sx>0 and 1 or -1
  else ny=sy>0 and 1 or -1 end
  -- Solo un giro por paso; nunca se puede invertir sobre el cuello.
  if pending or (nx == -dx and ny == -dy) then return end
  pending={x=nx,y=ny}
  if phase=="ready" then
    math.randomseed(tacmag.now_ms())
    phase,clock="play",tacmag.now_ms()
  end
end)
tacmag.every(100,function()
  if phase~="play" then return end
  local period=math.max(350,800-score*50)
  if elapsed(clock)>=period then
    clock=tacmag.now_ms()
    move()
  end
end)
refresh_field()
restart()
