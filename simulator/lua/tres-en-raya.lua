-- Tres en raya: el maestro mantiene el estado global.
local board = {0,0,0, 0,0,0, 0,0,0}
local turn = "X"
local winner = nil

local lines = {
  {1,2,3}, {4,5,6}, {7,8,9},
  {1,4,7}, {2,5,8}, {3,6,9},
  {1,5,9}, {3,5,7}
}

local function check_winner()
  for _, line in ipairs(lines) do
    local a = board[line[1]]
    if a ~= 0 and a == board[line[2]] and a == board[line[3]] then
      return a
    end
  end
  for i = 1, 9 do
    if board[i] == 0 then return nil end
  end
  return "draw"
end

local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    local cell = tacmag.region_index(pixel, 0, 0, 3, 3)
    if cell == nil then
      tacmag.off(pixel)
    elseif board[cell + 1] == "X" then
      tacmag.light(pixel, "#22d3ee")
    elseif board[cell + 1] == "O" then
      tacmag.light(pixel, "#f472b6")
    else
      tacmag.light(pixel, "#334155", 0.25)
    end
  end
end

tacmag.on_touch(function(pixel)
  if winner ~= nil then
    board = {0,0,0, 0,0,0, 0,0,0}
    turn = "X"
    winner = nil
    render()
    return
  end

  local cell = tacmag.region_index(pixel, 0, 0, 3, 3)
  if cell == nil or board[cell + 1] ~= 0 then return end

  board[cell + 1] = turn
  winner = check_winner()
  if winner == nil then
    turn = (turn == "X") and "O" or "X"
  end
  render()
end)

tacmag.on_shape(render)
render()
