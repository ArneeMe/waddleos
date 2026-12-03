-- Vær: the forecast from MET Norge for your places, and for where you are when
-- the T5 has a GPS fix. Places are found in Kartverket's place names. The last
-- forecast for each place stays on the card, so it can be read without a net.
-- By the sea it also shows the next high and low water from Kartverket.

local AGENT = "waddleos-vaer/1 github.com/ArneeMe/waddleos"
local W, H = screen.width(), screen.height()
local ROW_H = 76
local PAD = 20

local places = {}      -- {name=, lat=, lon=}
local here = nil       -- {name="Her", lat=, lon=} with a GPS fix
local results = {}     -- search results
local screenName = "list"  -- list, search, place
local current = nil    -- the open place
local forecast = nil   -- {fetched=, hours={}, days={}}
local week = false
local busy = nil       -- what tick() is to fetch: "forecast" or "search"
local query = ""
local message = ""
local rows = {}        -- {y=, h=, act=function} for taps on this screen
local focus = 1

-- --- JSON -----------------------------------------------------------------------

local function decode(s)
  local pos = 1
  local escapes = {b = "\b", f = "\f", n = "\n", r = "\r", t = "\t"}
  local function ws() pos = s:find("[^ \t\r\n]", pos) or #s + 1 end
  local function str()
    local i, parts = pos + 1, {}
    while true do
      local j = s:find('["\\]', i)
      if not j then error("ødelagt svar") end
      parts[#parts + 1] = s:sub(i, j - 1)
      if s:sub(j, j) == '"' then
        pos = j + 1
        return table.concat(parts)
      end
      local c = s:sub(j + 1, j + 1)
      if c == "u" then
        parts[#parts + 1] = utf8.char(tonumber(s:sub(j + 2, j + 5), 16) or 63)
        i = j + 6
      else
        parts[#parts + 1] = escapes[c] or c
        i = j + 2
      end
    end
  end
  local value
  value = function()
    ws()
    local c = s:sub(pos, pos)
    if c == "{" then
      local t = {}
      pos = pos + 1
      ws()
      if s:sub(pos, pos) == "}" then pos = pos + 1 return t end
      while true do
        ws()
        local k = str()
        ws()
        pos = pos + 1
        t[k] = value()
        ws()
        c = s:sub(pos, pos)
        pos = pos + 1
        if c == "}" then return t end
      end
    elseif c == "[" then
      local t = {}
      pos = pos + 1
      ws()
      if s:sub(pos, pos) == "]" then pos = pos + 1 return t end
      while true do
        t[#t + 1] = value()
        ws()
        c = s:sub(pos, pos)
        pos = pos + 1
        if c == "]" then return t end
      end
    elseif c == '"' then
      return str()
    elseif c == "t" then
      pos = pos + 4
      return true
    elseif c == "f" then
      pos = pos + 5
      return false
    elseif c == "n" then
      pos = pos + 4
      return nil
    end
    local num = s:match("^-?[%d.eE+-]+", pos)
    if not num then error("ødelagt svar") end
    pos = pos + #num
    return tonumber(num)
  end
  return value()
end

-- --- Time -----------------------------------------------------------------------

local function daysFromCivil(y, m, d)
  y = m <= 2 and y - 1 or y
  local era = (y >= 0 and y or y - 399) // 400
  local yoe = y - era * 400
  local doy = (153 * (m + (m > 2 and -3 or 9)) + 2) // 5 + d - 1
  local doe = yoe * 365 + yoe // 4 - yoe // 100 + doy
  return era * 146097 + doe - 719468
end

-- "2026-12-03T20:00:00Z" -> unix seconds
local function parseTime(text)
  local y, mo, d, h, mi = text:match("^(%d+)-(%d+)-(%d+)T(%d+):(%d+)")
  if not y then return 0 end
  return daysFromCivil(tonumber(y), tonumber(mo), tonumber(d)) * 86400 + tonumber(h) * 3600 + tonumber(mi) * 60
end

local function hhmm(t)
  local l = app.localtime(t)
  return string.format("%02d:%02d", l.hour, l.min)
end

local DAYS = {"man", "tir", "ons", "tor", "fre", "lør", "søn"}

-- Sunrise and sunset for the local day of t (the sunrise equation, as in Flo).
-- Days are counted from J2000 to keep 32-bit floats precise enough.
local function sun(t, lat, lon)
  local l = app.localtime(t)
  local rad = math.pi / 180
  local n = daysFromCivil(l.year, l.month, l.day) - 10957 + 0.0008
  local j = n - lon / 360
  local m = (357.5291 + 0.98560028 * j) % 360
  local c = 1.9148 * math.sin(m * rad) + 0.02 * math.sin(2 * m * rad) + 0.0003 * math.sin(3 * m * rad)
  local ecl = (m + c + 180 + 102.9372) % 360
  local transit = j + 0.0053 * math.sin(m * rad) - 0.0069 * math.sin(2 * ecl * rad)
  local decl = math.asin(math.sin(ecl * rad) * math.sin(23.4397 * rad))
  local cosw = (math.sin(-0.833 * rad) - math.sin(lat * rad) * math.sin(decl)) / (math.cos(lat * rad) * math.cos(decl))
  if cosw > 1 then return "Sola står ikke opp i dag" end
  if cosw < -1 then return "Sola er oppe hele døgnet" end
  local w = math.acos(cosw) / rad / 360
  local function unix(days)
    local whole = math.floor(days)
    return 946728000 + whole * 86400 + math.floor((days - whole) * 86400)
  end
  return "Sol opp " .. hhmm(unix(transit - w)) .. " · ned " .. hhmm(unix(transit + w))
end

-- --- Words ----------------------------------------------------------------------

local function word(symbol)
  symbol = symbol or ""
  if symbol:find("thunder") then return "torden" end
  if symbol:find("sleet") then return "sludd" end
  if symbol:find("snow") then return "snø" end
  if symbol:find("heavyrain") then return "kraftig regn" end
  if symbol:find("lightrain") then return "lett regn" end
  if symbol:find("rain") then return "regn" end
  if symbol:find("^fog") then return "tåke" end
  if symbol:find("^cloudy") then return "skyet" end
  if symbol:find("^partlycloudy") then return "delvis skyet" end
  if symbol:find("^fair") then return "lettskyet" end
  if symbol:find("^clearsky") then return "klart" end
  return symbol
end

local function degrees(t) return (string.format("%.0f°", t):gsub("^%-0°", "0°")) end

-- --- Places ---------------------------------------------------------------------

local function loadPlaces()
  places = {}
  for line in (storage.read("steder.txt") or ""):gmatch("[^\n]+") do
    local name, lat, lon = line:match("^(.-)|([-%d.]+)|([-%d.]+)$")
    if name then places[#places + 1] = {name = name, lat = tonumber(lat), lon = tonumber(lon)} end
  end
end

local function savePlaces()
  local lines = {}
  for _, p in ipairs(places) do lines[#lines + 1] = string.format("%s|%.4f|%.4f", p.name, p.lat, p.lon) end
  storage.write("steder.txt", table.concat(lines, "\n"))
end

local function cacheName(p, kind)
  return (string.format("%s_%.2f_%.2f.txt", kind or "varsel", p.lat, p.lon):gsub("-", "m"))
end

-- --- Forecast -------------------------------------------------------------------

local function readForecast(body, fetched)
  local doc = decode(body)
  local series = doc.properties.timeseries
  local now = app.time()
  local hours, byDay, order = {}, {}, {}
  for _, s in ipairs(series) do
    local t = parseTime(s.time)
    local data = s.data
    local d = data.instant.details
    local one, six = data.next_1_hours, data.next_6_hours
    local period = one or six
    local rain = period and period.details and period.details.precipitation_amount or 0
    local symbol = period and period.summary and period.summary.symbol_code
    if one and #hours < 25 and t + 3600 > now then
      hours[#hours + 1] = {t = t, temp = d.air_temperature, wind = d.wind_speed or 0, rain = rain, symbol = symbol}
    end
    local l = app.localtime(t)
    local key = l.year * 10000 + l.month * 100 + l.day
    local day = byDay[key]
    if not day then
      day = {wday = l.wday, day = l.day, min = d.air_temperature, max = d.air_temperature, rain = 0, until_ = 0,
             symbol = symbol, noon = 99}
      byDay[key] = day
      order[#order + 1] = key
    end
    day.min = math.min(day.min, d.air_temperature)
    day.max = math.max(day.max, d.air_temperature)
    if t >= day.until_ then
      day.rain = day.rain + rain
      day.until_ = t + (one and 3600 or 21600)
    end
    if symbol and math.abs(l.hour - 12) < day.noon then
      day.noon = math.abs(l.hour - 12)
      day.symbol = symbol
    end
  end
  local days = {}
  for i = 2, math.min(#order, 8) do days[#days + 1] = byDay[order[i]] end
  return {fetched = fetched, hours = hours, days = days}
end

-- Kartverket's tide table: high and low water. "2026-12-03T05:12:00+01:00".
local tide = nil  -- {{t=, cm=, high=}, ...}, or {} where there is no tide

local function readTide(body)
  local out = {}
  for attrs in body:gmatch("<waterlevel([^>]*)>") do
    local value, time, flag = attrs:match('value="([-%d.]+)"'), attrs:match('time="([^"]+)"'), attrs:match('flag="(%a+)"')
    local y, mo, d, h, mi, sign, oh, om = (time or ""):match("^(%d+)-(%d+)-(%d+)T(%d+):(%d+):%d+([+-])(%d+):(%d+)")
    if value and y and flag then
      local t = daysFromCivil(tonumber(y), tonumber(mo), tonumber(d)) * 86400 + tonumber(h) * 3600 + tonumber(mi) * 60
      local offset = tonumber(oh) * 3600 + tonumber(om) * 60
      out[#out + 1] = {t = sign == "+" and t - offset or t + offset, cm = tonumber(value), high = flag == "high"}
    end
  end
  return out
end

local function fetchTide()
  local from = app.time() - 3600
  local function stamp(t)
    local l = app.localtime(t)
    return string.format("%04d-%02d-%02dT%02d:%02d", l.year, l.month, l.day, l.hour, l.min)
  end
  local url = "https://vannstand.kartverket.no/tideapi.php?tide_request=locationdata&datatype=tab&refcode=cd&lang=nb"
    .. "&dst=1&tzone=1" .. string.format("&lat=%.5f&lon=%.5f", current.lat, current.lon)
    .. "&fromtime=" .. stamp(from) .. "&totime=" .. stamp(from + 2 * 86400)
  local body = net.get(url, {agent = AGENT})
  if not body then return end
  tide = readTide(body)
  storage.write(cacheName(current, "tidevann"), body)
end

local function tideLine()
  if not tide then return nil end
  local parts = {}
  for _, w in ipairs(tide) do
    if w.t > app.time() and #parts < 2 then
      parts[#parts + 1] = (w.high and "Flo " or "Fjære ") .. hhmm(w.t) .. string.format(" (%.0f cm)", w.cm)
    end
  end
  return #parts > 0 and table.concat(parts, " · ") or nil
end

local function open(p)
  current, forecast, week, message = p, nil, false, ""
  screenName = "place"
  -- What is on the card first; fetched again when older than an hour.
  local cached = storage.read(cacheName(p))
  if cached then
    local when, body = cached:match("^(%d+)\n(.*)$")
    local ok, f = pcall(readForecast, body or "", tonumber(when or 0))
    if ok then forecast = f end
  end
  local tideText = storage.read(cacheName(p, "tidevann"))
  tide = tideText and readTide(tideText) or nil
  if not forecast or app.time() - forecast.fetched > 3600 then busy = "forecast" end
  app.every(busy and 100 or 0)
  app.redraw("half")
end

local function fetchForecast()
  local url = string.format("https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=%.4f&lon=%.4f",
    current.lat, current.lon)
  local body, err = net.get(url, {agent = AGENT})
  if not body then
    message = forecast and "Uten nett: viser varselet fra " .. hhmm(forecast.fetched) or ("Fikk ikke hentet: " .. (err or ""))
    return
  end
  local ok, f = pcall(readForecast, body, app.time())
  if not ok then
    message = "Forsto ikke svaret fra MET"
    return
  end
  forecast = f
  storage.write(cacheName(current), app.time() .. "\n" .. body)
  fetchTide()
end

local function urlencode(text)
  return (text:gsub("[^%w%-_.~]", function(c) return string.format("%%%02X", c:byte()) end))
end

local function search()
  results = {}
  local body, err = net.get("https://ws.geonorge.no/stedsnavn/v1/navn?fuzzy=true&utkoordsys=4258&treffPerSide=8&sok="
    .. urlencode(query), {agent = AGENT})
  if not body then
    message = "Fikk ikke søkt: " .. (err or "")
    return
  end
  local ok, doc = pcall(decode, body)
  if not ok or not doc.navn then
    message = "Forsto ikke svaret fra Kartverket"
    return
  end
  for _, n in ipairs(doc.navn) do
    local point = n.representasjonspunkt
    local name = (n.stedsnavn and n.stedsnavn[1] and n.stedsnavn[1]["skrivemåte"]) or n["skrivemåte"] or "?"
    local kommune = n.kommuner and n.kommuner[1] and n.kommuner[1].kommunenavn
    local kind = n.navneobjekttype or ""
    local note = {}
    if kommune and kommune ~= name then note[#note + 1] = kommune end
    if kind ~= "" then note[#note + 1] = kind end
    if point then
      results[#results + 1] = {name = name, note = table.concat(note, ", "), lat = point["nord"], lon = point["øst"]}
    end
  end
  message = #results == 0 and "Fant ingen steder" or ""
end

-- --- App ------------------------------------------------------------------------

function start()
  loadPlaces()
  local lat, lon = app.position()
  if lat then here = {name = "Her du er", lat = lat, lon = lon} end
end

function tick()
  local what = busy
  busy = nil
  app.every(0)
  if what == "forecast" then fetchForecast() elseif what == "search" then search() end
  app.redraw("half")
end

local function texts(lines, x, y, opts)
  for i, line in ipairs(lines) do screen.text(x, y + (i - 1) * screen.lineHeight(opts and opts.size), line, opts) end
end

local function row(y, h, act, focused)
  rows[#rows + 1] = {y = y, h = h, act = act}
  if focused then screen.rect(0, y, 6, h - 4, {fill = true}) end
  screen.line(PAD, y + h - 2, W - PAD, y + h - 2)
end

local function drawList(top)
  local list = {}
  if here then list[#list + 1] = here end
  for _, p in ipairs(places) do list[#list + 1] = p end
  local y = top
  for i, p in ipairs(list) do
    if y + ROW_H > H - 140 then break end
    screen.text(PAD, y + 22, p.name, {bold = true})
    if p == here then screen.text(PAD, y + 50, string.format("%.3f, %.3f", p.lat, p.lon), {size = "small"}) end
    row(y, ROW_H, function() open(p) end, focus == i)
    y = y + ROW_H
  end
  if #list == 0 then
    texts(screen.wrap("Ingen steder ennå. Legg til et sted, så hentes været når du åpner det.", W - 2 * PAD,
      {size = "small"}), PAD, y + 10, {size = "small"})
    y = y + 100
  end
  local addY = y + 20
  screen.rect(PAD, addY, W - 2 * PAD, 64, {radius = 12, width = focus == #list + 1 and 3 or 1})
  local label = "Legg til sted"
  screen.text((W - screen.textWidth(label, {bold = true})) // 2, addY + 18, label, {bold = true})
  rows[#rows + 1] = {y = addY, h = 64, act = function() app.ask("Hvilket sted?", "") end}
  screen.text(PAD, H - 50, "Data fra MET Norge og Kartverket.", {size = "small"})
end

local function drawSearch(top)
  if busy then
    screen.text(PAD, top + 30, "Søker etter " .. query .. " …", {bold = true})
    return
  end
  if message ~= "" then screen.text(PAD, top + 10, message, {size = "small", bold = true}) end
  local y = top + (message ~= "" and 40 or 0)
  for i, r in ipairs(results) do
    if y + ROW_H > H - 60 then break end
    screen.text(PAD, y + 14, r.name, {bold = true})
    screen.text(PAD, y + 46, r.note, {size = "small"})
    row(y, ROW_H, function()
      places[#places + 1] = {name = r.name, lat = r.lat, lon = r.lon}
      savePlaces()
      open(places[#places])
    end, focus == i)
    y = y + ROW_H
  end
end

local function hourRow(y, h, label)
  screen.text(PAD, y, label, {size = "small"})
  screen.text(PAD + 110, y, word(h.symbol))
  if h.rain > 0 then screen.text(PAD + 110, y + 30, string.format("Regn %.1f mm", h.rain), {size = "small", bold = true}) end
  local temp = degrees(h.temp)
  screen.text(W - PAD - screen.textWidth(temp, {bold = true}), y, temp, {bold = true})
end

local function drawPlace(top)
  local y = top
  if not forecast then
    screen.text(PAD, y + 30, busy and "Henter varselet …" or message, {bold = true})
    return
  end
  local now = forecast.hours[1]
  if now then
    screen.text(PAD, y + 10, degrees(now.temp), {size = "big", bold = true})
    screen.text(PAD + 130, y + 10, word(now.symbol), {bold = true})
    screen.text(PAD + 130, y + 44, string.format("Vind %.0f m/s", now.wind), {size = "small"})
    y = y + 90
  end
  screen.text(PAD, y, sun(app.time(), current.lat, current.lon), {size = "small"})
  y = y + 34
  local tideNext = tideLine()
  if tideNext then
    screen.text(PAD, y, tideNext, {size = "small"})
    y = y + 34
  end
  local note = message ~= "" and message or (busy and "Henter nytt varsel …" or ("Hentet " .. hhmm(forecast.fetched)))
  screen.text(PAD, y, note, {size = "small", bold = message ~= ""})
  y = y + 44
  -- "I dag" and "7 dager"
  local bw = (W - 2 * PAD - 16) // 2
  for i, label in ipairs({"I dag", "7 dager"}) do
    local x = PAD + (i - 1) * (bw + 16)
    local on = (i == 2) == week
    screen.rect(x, y, bw, 56, {radius = 12, fill = on, width = 2})
    screen.text(x + (bw - screen.textWidth(label, {bold = true})) // 2, y + 14, label, {bold = true, white = on})
  end
  rows[#rows + 1] = {y = y, h = 56, act = function(x)
    week = x >= W // 2
    app.redraw("fast")
  end}
  y = y + 80
  local bottom = H - 120
  if not week then
    local rain = nil
    for i = 2, math.min(#forecast.hours, 13) do
      if forecast.hours[i].rain > 0 then rain = forecast.hours[i] break end
    end
    screen.text(PAD, y, rain and ("Regn fra kl. " .. hhmm(rain.t):sub(1, 2)) or "Ikke regn de neste 12 timene",
      {bold = rain ~= nil})
    y = y + 46
    for i = 2, #forecast.hours do
      if y + 60 > bottom then break end
      local h = forecast.hours[i]
      if h.t > app.time() then
        hourRow(y, h, hhmm(h.t):sub(1, 2))
        y = y + (h.rain > 0 and 66 or 44)
      end
    end
  else
    for _, d in ipairs(forecast.days) do
      if y + 60 > bottom then break end
      screen.text(PAD, y, DAYS[d.wday] .. " " .. d.day .. ".", {size = "small"})
      screen.text(PAD + 110, y, word(d.symbol))
      if d.rain >= 0.5 then screen.text(PAD + 110, y + 30, string.format("Regn %.1f mm", d.rain), {size = "small", bold = true}) end
      local temp = string.format("%.0f–%s", d.min, degrees(d.max))
      screen.text(W - PAD - screen.textWidth(temp, {bold = true}), y, temp, {bold = true})
      y = y + (d.rain >= 0.5 and 70 or 48)
    end
  end
  screen.text(PAD, H - 50, "Data fra MET Norge og Kartverket.", {size = "small"})
  if current ~= here then
    local label = "Fjern sted"
    local w = screen.textWidth(label, {size = "small", bold = true})
    screen.text(W - PAD - w, H - 50, label, {size = "small", bold = true})
    rows[#rows + 1] = {y = H - 70, h = 70, x = W // 2, act = function()
      for i, p in ipairs(places) do
        if p == current then table.remove(places, i) break end
      end
      savePlaces()
      storage.remove(cacheName(current))
      storage.remove(cacheName(current, "tidevann"))
      screenName, current = "list", nil
      app.redraw("half")
    end}
  end
end

function draw()
  screen.clear()
  rows = {}
  if screenName == "list" then
    drawList(screen.header("Vær"))
  elseif screenName == "search" then
    drawSearch(screen.header("Velg sted"))
  else
    drawPlace(screen.header(current.name))
  end
end

function answer(text)
  if not text or text == "" then return end
  query, results, message = text, {}, ""
  screenName, focus, busy = "search", 1, "search"
  app.every(100)
  app.redraw("half")
end

function tap(x, y)
  if busy then return end
  for _, r in ipairs(rows) do
    if y >= r.y and y < r.y + r.h and (not r.x or x >= r.x) then
      r.act(x)
      return
    end
  end
end

-- Without touch: up/down choose, ok opens; left/right switch between today and
-- the week, or go back to the list.
function button(name)
  if busy then return end
  if screenName == "place" then
    if name == "left" or name == "right" or name == "next" or name == "prev" then
      week = not week
      app.redraw("fast")
    elseif name == "ok" then
      screenName, focus = "list", 1
      app.redraw("half")
    end
    return
  end
  local count = screenName == "list" and (#places + (here and 1 or 0) + 1) or #results
  if name == "down" or name == "up" then
    focus = math.max(1, math.min(count, focus + (name == "down" and 1 or -1)))
    app.redraw("fast")
  elseif name == "ok" then
    local r = rows[focus]
    if r then r.act(0) end
  end
end
