-- Type P6060_NAT ("|" = Enter) at P6060_NAT_AT; press port fields listed in P6060_PRESS
-- ("time:PORT:Field name;time:PORT:Field name"), each held 100 ms; snapshots like natkey.lua
local tk = tonumber(os.getenv("P6060_NAT_AT") or "8")
local text = (os.getenv("P6060_NAT") or ""):gsub("|", "\r")
local t0 = tonumber(os.getenv("P6060_SNAP_AT") or "0")
local t1 = tonumber(os.getenv("P6060_SNAP_END") or "0")
local st = tonumber(os.getenv("P6060_SNAP_STEP") or "0.5")
local presses = {}
for t, port, field in string.gmatch(os.getenv("P6060_PRESS") or "", "([%d%.]+):([^:;]+):([^;]+)") do
  presses[#presses + 1] = { t = tonumber(t), port = port, field = field, state = 0 }
end
local typed = false
local tk2 = tonumber(os.getenv("P6060_NAT2_AT") or "0")
local text2 = (os.getenv("P6060_NAT2") or ""):gsub("|", "\r")
local typed2 = text2 == ""
local nxt = t0
_p6060_pr = emu.register_periodic(function()
  local t = manager.machine.time:as_double()
  if not typed and t >= tk then
    typed = true
    manager.machine.natkeyboard:post(text)
  end
  if not typed2 and t >= tk2 then
    typed2 = true
    manager.machine.natkeyboard:post(text2)
  end
  for _, p in ipairs(presses) do
    local f = manager.machine.ioport.ports[":" .. p.port].fields[p.field]
    if p.state == 0 and t >= p.t then
      f:set_value(1); p.state = 1
    elseif p.state == 1 and t >= p.t + 0.1 then
      f:clear_value(); p.state = 2
    end
  end
  if t >= nxt then
    manager.machine.video:snapshot()
    nxt = nxt + st
    if nxt > t1 then manager.machine:exit() end
  end
end)
