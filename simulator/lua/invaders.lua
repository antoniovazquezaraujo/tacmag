-- Invaders táctil: rectángulo de al menos 3x4.
-- Dos teclas inferiores azules (izquierda/derecha); justo encima,
-- dos teclas naranjas de disparo. Se ocultan al comenzar la partida.
-- Cualquier tecla válida empieza la partida; la nave cian comparte
-- la última fila. Verde = enemigo; amarillo = disparo; blanco = impacto.
local ship, width, height, center = 1, 0, 0, 1
local invaders, bullet, explosions, muzzle = {}, nil, {}, nil
local score, tick, over_at, intro_at = 0, 0, 0, 0
local phase, seeded = "invalid", false
local pixels, painted, shape_key = {}, {}, nil
local candidate, candidate_since = nil, 0
local function elapsed(t) return (tacmag.now_ms()-t)%4294967296 end
local function level() return math.floor(score / 5) + 1 end
-- Descubrimiento distribuido: una pérdida fugaz de anuncios no es
-- una retirada física. Espera 600 ms de una geometría nueva estable
-- antes de reiniciar la partida. Durante la reconexión no avanzamos.
local function refresh_shape(initial)
  local s, list = tacmag.shape(), tacmag.pixels()
  local keys = {}
  for _,p in ipairs(list) do keys[#keys+1]=p.id..":"..p.x..","..p.y end
  table.sort(keys)
  local sig=table.concat(keys,";")
  if sig==shape_key then
    if candidate then candidate=nil;painted={} end
    return false
  end
  if not initial then
    if sig~=candidate then candidate,candidate_since=sig,tacmag.now_ms();return false end
    if elapsed(candidate_since)<600 then return false end
  end
  candidate=nil
  shape_key,pixels,painted,width,height=sig,list,{},s.width,s.height
  center=math.floor(width/2)
  return true
end
local function valid() return width>=3 and height>=4 and #pixels==width*height end
local function invader_at(x,y)
  for i,inv in ipairs(invaders) do if inv.x==x and inv.y==y then return i end end
end
local function spawn()
  local start=center
  if score>0 or #invaders>0 then start=math.random(0,width-1) end
  for i=0,width-1 do
    local x=(start+i)%width
    if not invader_at(x,0) then invaders[#invaders+1]={x=x,y=0};return end
  end
end
-- El impacto ilumina exclusivamente la casilla alcanzada y se apaga
-- progresivamente: blanco, ámbar, naranja y brasa roja.
local explosion_colors={"#ffffff","#ffffff","#ffb300","#ff8c26","#f43f12","#4a0900"}
local explosion_ticks=#explosion_colors
local function explosion_color(x,y)
  for i=#explosions,1,-1 do
    local e=explosions[i]
    if e.x==x and e.y==y then return explosion_colors[explosion_ticks-e.ttl+1] end
  end
end
local function color_at(p)
  local x,y=p.x,p.y
  if phase=="invalid" then return "#503000",1 end
  if phase=="over" then return "#ef4444",1 end
  local edge=x==0 or x==width-1
  if phase=="ready" and edge then
    -- Dos destellos de presentación y después quedan visibles hasta iniciar.
    local visible=elapsed(intro_at)>=1200 or math.floor(elapsed(intro_at)/300)%2==0
    if y==height-1 then return "#3b82f6",visible and 1 or 0 end
    if y==height-2 then return "#ff8c26",visible and 1 or 0 end
  end
  if y==height-1 then
    if muzzle and muzzle.x==x and elapsed(muzzle.at)<250 then return "#ffffff",1 end
    if x==ship then return "#22d3ee",1 end
    return nil,0
  end
  local fire=explosion_color(x,y)
  if fire then return fire,1 end
  if invader_at(x,y) then return "#22c55e",0.65 end
  if bullet and bullet.x==x and bullet.y==y then return "#fde68a",1 end
  return nil,0
end
local function render()
  -- Solo enviar los LED que cambian. Si la cola está llena, reintentar
  -- ese píxel en el siguiente tick en lugar de inundar la red.
  for _,p in ipairs(pixels) do
    local color,br=color_at(p)
    local value=(color or "off")..":"..br
    if painted[p.id]~=value then
      local ok
      if color then ok=tacmag.light(p,color,br) else ok=tacmag.off(p) end
      if ok then painted[p.id]=value end
    end
  end
end
local function restart()
  ship=center;invaders={};bullet=nil;explosions={};muzzle=nil;score=0;tick=0
  if not valid() then
    phase="invalid";tacmag.log("Invaders: monta un rectángulo de al menos 3x4.")
  else
    phase="ready";intro_at=tacmag.now_ms();spawn()
    tacmag.log("Invaders: toca una tecla azul inferior para mover o una naranja, justo encima, para disparar. Los controles se apagan al comenzar.")
  end
  render()
end
local function hit()
  if not bullet then return end
  local i=invader_at(bullet.x,bullet.y)
  if not i then return end
  explosions[#explosions+1]={x=bullet.x,y=bullet.y,ttl=explosion_ticks}
  table.remove(invaders,i);bullet=nil;score=score+1
  tacmag.sound.note(880,120,1)
  tacmag.log(string.format("invaders: derribado, puntos %d nivel %d",score,level()))
end
tacmag.every(100,function()
  if candidate then if refresh_shape(false) then restart() end; if candidate then return end end
  if phase~="play" then render();return end
  tick=tick+1
  for i=#explosions,1,-1 do
    explosions[i].ttl=explosions[i].ttl-1
    if explosions[i].ttl<=0 then table.remove(explosions,i) end
  end
  if bullet and tick%2==0 then bullet.y=bullet.y-1;if bullet.y<0 then bullet=nil else hit() end end
  if tick%math.max(5,14-level())==0 then
    for _,inv in ipairs(invaders) do inv.y=inv.y+1 end
    for _,inv in ipairs(invaders) do
      if inv.y>=height-1 then
        phase="over";over_at=tacmag.now_ms();bullet=nil
        tacmag.sound.note(160,500,1)
        tacmag.log(string.format("invaders: fin, puntos %d. Toque para reiniciar",score))
        render();return
      end
    end
    hit()
  end
  if tick%24==0 and #invaders<math.min(3,width) then spawn() end
  render()
end)
tacmag.on_touch(function(p)
  if phase=="invalid" or candidate then return end
  if phase=="over" then if elapsed(over_at)>=600 then restart() end;return end
  local edge=p.x==0 or p.x==width-1
  local move=edge and p.y==height-1
  local fire=edge and p.y==height-2
  if not move and not fire then return end
  if not seeded then math.randomseed(tacmag.now_ms());seeded=true end
  if phase=="ready" then phase="play";tick=0 end
  if move then
    if p.x==0 then ship=math.max(0,ship-1) else ship=math.min(width-1,ship+1) end
  elseif fire and not bullet then
    muzzle={x=ship,at=tacmag.now_ms()}
    bullet={x=ship,y=height-2};tacmag.sound.note(1200,60,1);hit()
  end
  render()
end)
tacmag.on_shape(function() if refresh_shape(false) then restart() end end)
refresh_shape(true);restart()
