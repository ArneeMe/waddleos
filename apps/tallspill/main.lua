-- Tallspill: the numbers round from Countdown. Draw six numbers and a target,
-- 30 seconds on the clock, then see the shortest ways to reach it. Numbers from
-- the TV can be typed in instead ("Skriv inn").
--
-- The search tries one step, then two, and so on, so the first answers found
-- are the shortest; it runs a little at a time from tick() to keep the screen
-- alive.

local W, H = screen.width(), screen.height()
local PAD = 20
local TIME = 30
local MAX_SHOWN = 5

local large = 1          -- how many of 25, 50, 75, 100
local numbers = {}
local target = nil
local deadline = nil     -- app.millis() when the time is up
local solver = nil       -- the running search (a coroutine)
local result = nil       -- {distance=, count=, ways={{steps}}}
local progress = ""
local buttons = {}       -- {x=, y=, w=, h=, act=}

-- --- The search -----------------------------------------------------------------

local function search(list, goal)
  local best, found, keys = math.huge, {}, {}
  local closest, closestValue = nil, nil  -- the closest value and its steps, when nothing hits
  local stack = {}         -- the steps so far: {a, op, b, r}
  local nodes = 0

  local function steps()
    local out = {}
    for i, s in ipairs(stack) do out[i] = s[1] .. " " .. s[2] .. " " .. s[3] .. " = " .. s[4] end
    return out
  end

  local function record(value)
    local d = math.abs(value - goal)
    if d < best then
      best, closestValue = d, value
      closest = steps()
    end
  end

  -- Every way of combining two of vals, depth steps deep; hits are counted
  -- only on the last step, so each answer is as short as it can be.
  local function walk(vals, depth)
    nodes = nodes + 1
    if nodes % 1500 == 0 then coroutine.yield() end
    local n = #vals
    for i = 1, n - 1 do
      for j = i + 1, n do
        local a, b = vals[i], vals[j]
        if a < b then a, b = b, a end
        local rest = {}
        for k = 1, n do
          if k ~= i and k ~= j then rest[#rest + 1] = vals[k] end
        end
        local function try(r, op)
          stack[#stack + 1] = {a, op, b, r}
          if depth == 1 then
            record(r)
            if r == goal then
              local s = steps()
              local sorted = {table.unpack(s)}
              table.sort(sorted)
              local key = table.concat(sorted, "|")
              if not keys[key] then
                keys[key] = true
                found[#found + 1] = s
              end
            end
          elseif #rest > 0 then
            rest[#rest + 1] = r
            walk(rest, depth - 1)
            rest[#rest] = nil
          end
          stack[#stack] = nil
        end
        try(a + b, "+")
        if a ~= b and a - b ~= b then try(a - b, "−") end
        if b ~= 1 then try(a * b, "×") end
        if b ~= 1 and a % b == 0 and a // b ~= b then try(a // b, "÷") end
      end
    end
  end

  for _, v in ipairs(list) do
    if v == goal then return {distance = 0, count = 1, ways = {{}}} end
    record(v)
  end
  for depth = 1, #list - 1 do
    progress = "Prøver " .. depth .. " steg …"
    coroutine.yield()
    walk(list, depth)
    if #found > 0 then return {distance = 0, count = #found, ways = found} end
  end
  return {distance = best, value = closestValue, count = 1, ways = {closest or {}}}
end

local function startSolve()
  if not target or #numbers == 0 then return end
  deadline = nil
  result = nil
  local list, goal = {table.unpack(numbers)}, target
  solver = coroutine.create(function() return search(list, goal) end)
  progress = "Regner …"
  app.every(50)
  app.redraw("fast")
end

-- --- Rounds ---------------------------------------------------------------------

local function draw_round()
  local big = {25, 50, 75, 100}
  local small = {}
  for n = 1, 10 do small[#small + 1] = n small[#small + 1] = n end
  numbers = {}
  for _ = 1, large do numbers[#numbers + 1] = table.remove(big, math.random(#big)) end
  for _ = large + 1, 6 do numbers[#numbers + 1] = table.remove(small, math.random(#small)) end
  target = math.random(100, 999)
  result, solver = nil, nil
  deadline = app.millis() + TIME * 1000
  app.every(1000)
  app.redraw("half")
end

function start()
  math.randomseed(app.time() + app.millis())
end

function tick()
  if solver then
    local until_ = app.millis() + 400
    while app.millis() < until_ and coroutine.status(solver) ~= "dead" do
      local ok, value = coroutine.resume(solver)
      if not ok then
        progress = "Feil: " .. tostring(value)
        solver = nil
        break
      end
      if coroutine.status(solver) == "dead" then
        result, solver = value, nil
        break
      end
    end
    if not solver then app.every(0) end
    app.redraw("fast")
    return
  end
  if deadline then
    if app.millis() >= deadline then
      deadline = nil
      app.every(0)
    end
    app.redraw("fast")
  end
end

-- --- Drawing --------------------------------------------------------------------

local function knob(x, y, w, h, label, on, act)
  screen.rect(x, y, w, h, {radius = 12, fill = on, width = 2})
  screen.text(x + (w - screen.textWidth(label, {bold = true})) // 2, y + (h - screen.lineHeight()) // 2, label,
    {bold = true, white = on})
  buttons[#buttons + 1] = {x = x, y = y, w = w, h = h, act = act}
end

local function centered(y, text, opts)
  screen.text((W - screen.textWidth(text, opts)) // 2, y, text, opts)
end

function draw()
  screen.clear()
  buttons = {}
  local y = screen.header("Tallspill")
  screen.text(PAD, y, "Store tall", {size = "small"})
  y = y + 34
  local gap = 10
  local bw = (W - 2 * PAD - 4 * gap) // 5
  for n = 0, 4 do
    knob(PAD + n * (bw + gap), y, bw, 56, tostring(n), n == large, function()
      large = n
      app.redraw("fast")
    end)
  end
  y = y + 76
  local half = (W - 2 * PAD - 16) // 2
  knob(PAD, y, half, 64, "Trekk", true, draw_round)
  knob(PAD + half + 16, y, half, 64, "Skriv inn", false, function()
    app.ask("Seks tall og målet til slutt", "")
  end)
  y = y + 96
  if not target then
    for i, line in ipairs(screen.wrap("Velg hvor mange store tall, og trekk. Du har " .. TIME
      .. " sekunder på å nå målet med + − × ÷.", W - 2 * PAD, {size = "small"})) do
      screen.text(PAD, y + (i - 1) * screen.lineHeight("small"), line, {size = "small"})
    end
    return
  end
  centered(y, "Mål " .. target, {size = "big", bold = true})
  y = y + 70
  if deadline then
    local left = math.max(0, (deadline - app.millis() + 999) // 1000)
    centered(y, left .. " s", {bold = true})
  elseif not result and not solver then
    centered(y, "Tid ute", {bold = true})
  end
  y = y + 50
  local nw = (W - 2 * PAD - 5 * gap) // 6
  for i, n in ipairs(numbers) do
    local x = PAD + (i - 1) * (nw + gap)
    screen.rect(x, y, nw, 64, {radius = 10, width = 2})
    local text = tostring(n)
    screen.text(x + (nw - screen.textWidth(text, {bold = true})) // 2, y + 18, text, {bold = true})
  end
  y = y + 90
  if not result then
    if solver then
      screen.text(PAD, y, progress, {bold = true})
    else
      knob(PAD, y, W - 2 * PAD, 64, "Løs", false, startSolve)
    end
    return
  end
  local top
  if result.distance > 0 then
    top = "Ingen nøyaktig. Nærmest er " .. result.value .. ", " .. result.distance .. " unna."
  elseif result.count == 1 then
    top = "1 løsning."
  elseif result.count > MAX_SHOWN then
    top = result.count .. " løsninger. Viser " .. MAX_SHOWN .. "."
  else
    top = result.count .. " løsninger."
  end
  for _, line in ipairs(screen.wrap(top, W - 2 * PAD, {size = "small"})) do
    screen.text(PAD, y, line, {size = "small"})
    y = y + screen.lineHeight("small")
  end
  y = y + 10
  local lh = screen.lineHeight()
  for i = 1, math.min(MAX_SHOWN, #result.ways) do
    local way = result.ways[i]
    if y + #way * lh > H - 20 then break end
    if #way == 0 then screen.text(PAD, y, target .. " er et av tallene") y = y + lh end
    for _, s in ipairs(way) do
      screen.text(PAD, y, s)
      y = y + lh
    end
    screen.line(PAD, y + 6, W - PAD, y + 6)
    y = y + 16
  end
end

-- --- Input ----------------------------------------------------------------------

function answer(text)
  if not text then return end
  local list = {}
  for n in text:gmatch("%d+") do list[#list + 1] = tonumber(n) end
  if #list < 3 then return end
  target = table.remove(list)
  numbers = {}
  for i = 1, math.min(6, #list) do numbers[i] = list[i] end
  result, solver, deadline = nil, nil, nil
  app.redraw("half")
end

function tap(x, y)
  for _, b in ipairs(buttons) do
    if x >= b.x and x < b.x + b.w and y >= b.y and y < b.y + b.h then
      b.act()
      return
    end
  end
end

-- Without touch: ok draws a round, or solves it when one is on the table;
-- up and down choose how many large numbers.
function button(name)
  if name == "up" or name == "down" then
    large = math.max(0, math.min(4, large + (name == "up" and 1 or -1)))
    app.redraw("fast")
  elseif name == "ok" then
    if target and not result and not solver then startSolve() else draw_round() end
  end
end
